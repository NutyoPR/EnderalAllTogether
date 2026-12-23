#include "Party.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Forms.h"
#include "GlobalSync.h"
#include "Net.h"
#include "Papyrus.h"
#include "Parse.h"

namespace EAT::Party
{
    namespace
    {
        std::atomic<std::int64_t> g_quietUntil{ 0 };   // a release we ran ourselves is not shared back before this
        std::mutex                g_stepLock;          // script threads claim scene steps
        std::set<std::string>     g_claimedSteps;      // ClaimSceneStep, since this game loaded
        std::int64_t              g_surrenderUntil = 0;  // a second press can't pay before the first payment applied
        std::vector<std::int64_t> g_mountResets;         // main thread: when to reset the other players' animations

        // After a Myrad flight the leader lands well after the others arrive, so the reset is repeated a few times.
        constexpr std::int64_t kMountResetDelaysMs[] = { 500, 3000, 8000, 15000 };

        // A partner's Eye of the Storm slows this game until they say it ended, or this long after it should have. Per
        // player: with two casters, the first one ending must not speed this game up while the other's still runs.
        std::map<std::uint32_t, std::int64_t> g_slowTimeBy;  // main thread: player -> when their slowdown ends at the latest
        std::atomic<bool>                     g_slowedByParty{ false };  // !g_slowTimeBy.empty(), readable from script threads
        std::atomic<bool>                     g_slowingParty{ false };   // this player's own Eye of the Storm runs
        constexpr std::int64_t                kSlowTimeGraceMs = 3000;
        constexpr std::int64_t                kMaxSlowTimeMs = 60000;

        // A partner's Eldritch Blood, waiting until this game can apply it: the victim (and its target) loaded with 3D,
        // alive, the victim with a full AI process. Otherwise a game that runs the NPC's AI only once its player
        // arrives would never see the victim turn. Form IDs only; dropped when the original time runs out.
        struct PendingFrenzy
        {
            RE::FormID   victim;
            RE::FormID   target;  // 0: whoever it fights
            float        mult;
            std::int64_t endMs;
        };
        std::vector<PendingFrenzy> g_frenzies;  // main thread

        // The player went down: dead, or bleeding out (Skyrim Together's death: it brings the player back from a bleedout
        // instead of a real death, and Enderal's Well of Life ends one early). Main thread.
        bool g_playerWasDown = false;

        // Skyrim Together turns kill moves off (the KillMove global) once, when it connects. The global is saved, so a save
        // loaded in a party brings its own value back (1): kill moves played again and broke the other games' copies.
        constexpr RE::FormID kKillMoveGlobal = 0x00100F19;
        bool                 g_loggedKillMove = false;  // main thread: logged once per loaded game

        // A partner's travel this player follows (ShareTravel on their game): moved here, from the plugin, as soon as this
        // player is free (not in a menu, a conversation, furniture or on a horse), so both games load the destination at
        // the same time. The marker when this game has it loaded; otherwise its cell, worldspace and position (Ark's
        // signposts point at markers that only exist on a game whose player is near them). A newer trip replaces an older
        // one still waiting. Main thread.
        struct Arrival
        {
            RE::FormID   marker = 0;
            RE::FormID   cell = 0;   // interior cell (exterior cells are found from the worldspace and position)
            RE::FormID   world = 0;  // 0: interior
            RE::NiPoint3 position;
            float        angleZ = 0.0f;
            bool         hasPlace = false;
            std::int64_t untilMs = 0;  // still busy then: this player stays
        };
        std::optional<Arrival> g_arrival;
        constexpr std::int64_t kArriveWaitMs = 30000;

        std::int64_t NowMs()
        {
            using namespace std::chrono;
            return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
        }

        // Releasing runs Enderal's own stop functions, which share a release again: keep quiet for a few seconds.
        void RunRelease(const char* a_function)
        {
            g_quietUntil = NowMs() + 5000;
            Papyrus::Call(a_function, RE::MakeFunctionArguments());
        }

        // Puts the other players' characters on this game back into their normal animation state. The leader's Myrad
        // flight plays a paired "mount the dragon" animation; the leader's own game ends it, but the others kept playing
        // it on their copy of the leader, who then slid off into the distance until he reconnected.
        void ResetOtherPlayers()
        {
            const auto lists = RE::ProcessLists::GetSingleton();
            if (!lists || !Net::HasPeers())  // alone: nobody to reset, and a leveled NPC could pass for a player
                return;
            int count = 0;
            lists->ForEachHighActor([&](RE::Actor* a_actor) {
                if (IsOtherPlayer(a_actor)) {
                    a_actor->NotifyAnimationGraph("IdleForceDefaultState");
                    ++count;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (count)
                SKSE::log::info("reset the animation of {} other player(s)", count);
        }

        void ScheduleMountResets()
        {
            const auto now = NowMs();
            g_mountResets.clear();
            for (const auto delay : kMountResetDelaysMs)
                g_mountResets.push_back(now + delay);
        }

        // ---- Papyrus (EnderalAllTogether.psc) ----
        bool InCoop(RE::StaticFunctionTag*)
        {
            return Net::IsConnected();
        }

        // The party leader's game (it runs the NPCs), or the only game when playing alone. A snapshot taken on the main
        // thread: safe and immediate from any script thread.
        bool IsDesignatedPlayer(RE::StaticFunctionTag*)
        {
            return Net::IsReferenceSnapshot();
        }

        void ShareRelease(RE::StaticFunctionTag*)
        {
            const auto now = NowMs();
            // One release per scene, even if several stop functions run (possibly on different script threads).
            auto until = g_quietUntil.load();
            if (now < until || !g_quietUntil.compare_exchange_strong(until, now + 2000))
                return;
            Net::Queue(std::format("{}release", Msg::kRelease));
        }

        // T|<marker>|<cell>|<worldspace>|<x>|<y>|<z>|<angle z>: the marker for the games that have it loaded, the place for
        // the others (Ark's signposts point at markers that only exist on a game whose player is near them).
        void ShareTravel(RE::StaticFunctionTag*, RE::TESObjectREFR* a_destination)
        {
            if (!a_destination || !Net::HasPeersSnapshot())  // alone: nobody to follow
                return;
            const auto  cell = a_destination->GetParentCell();
            const auto  world = a_destination->GetWorldspace();
            const auto& pos = a_destination->GetPosition();
            SKSE::log::info("travelled to {:X} (cell {:X}, worldspace {:X}): the party follows", a_destination->GetFormID(),
                cell ? cell->GetFormID() : 0, world ? world->GetFormID() : 0);
            const auto marker = IsTemporary(a_destination->GetFormID()) ? 0 : a_destination->GetFormID();  // means another ref elsewhere
            Net::Queue(std::format("{}{:X}|{:X}|{:X}|{:.1f}|{:.1f}|{:.1f}|{:.4f}", Msg::kTravel, marker, cell ? cell->GetFormID() : 0,
                world ? world->GetFormID() : 0, pos.x, pos.y, pos.z, a_destination->GetAngleZ()));
        }

        // A step of a cutscene on the leader's game that the others' copies of the scene can't reach in time (MQ06's
        // vision waits there for an NPC only the leader's game moves): they run it from EnderalAllTogether.OnPartySceneStep.
        void ShareSceneStep(RE::StaticFunctionTag*, RE::BSFixedString a_step)
        {
            if (a_step.empty())
                return;
            if (!Net::IsReferenceSnapshot() || !Net::HasPeersSnapshot()) {
                SKSE::log::info("scene step {}: reached here ({}), not shared", a_step.c_str(), Net::HasPeersSnapshot() ? "member" : "solo");
                return;
            }
            SKSE::log::info("scene step {}: the party runs it too", a_step.c_str());
            Net::Queue(std::format("{}{}", Msg::kSceneStep, a_step.c_str()));
        }

        // True the first time a scene step is claimed on this game since it loaded: the step from the leader and this
        // game's own copy of the scene don't both run it.
        bool ClaimSceneStep(RE::StaticFunctionTag*, RE::BSFixedString a_step)
        {
            std::scoped_lock l(g_stepLock);
            const bool       first = g_claimedSteps.emplace(a_step.c_str()).second;
            SKSE::log::info("scene step {}: {}", a_step.c_str(), first ? "runs here" : "already ran here, skipped");
            return first;
        }

        // The Myrad flight ended on this (the leader's) game: the others reset their copy of this player.
        void ShareMountReset(RE::StaticFunctionTag*)
        {
            Net::Queue(std::format("{}mount", Msg::kMountReset));
        }

        // Eye of the Storm on this game: every other game slows down (or speeds up again) with it.
        void ShareSlowTime(RE::StaticFunctionTag*, bool a_start, float a_seconds)
        {
            g_slowingParty = a_start;
            if (a_start)
                Net::Queue(std::format("{}1|{}", Msg::kSlowTime, static_cast<std::int64_t>((std::clamp)(std::isfinite(a_seconds) ? a_seconds : 0.0f, 0.0f, 60.0f) * 1000.0f)));
            else
                Net::Queue(std::format("{}0", Msg::kSlowTime));
        }

        // True while a partner's Eye of the Storm slows this game (the talent's own end mustn't speed it up then).
        bool IsSlowedByParty(RE::StaticFunctionTag*)
        {
            return g_slowedByParty;
        }

        // True while this player's own Eye of the Storm runs (cast again during a partner's, it mustn't start twice).
        bool IsSlowingParty(RE::StaticFunctionTag*)
        {
            return g_slowingParty;
        }

        bool IsOtherPlayerNative(RE::StaticFunctionTag*, RE::Actor* a_actor)
        {
            return IsOtherPlayer(a_actor);
        }

        // Eldritch Blood on this game: the victim's AI may run on another player's game, which then turns it too. Only
        // actors from the game files: a spawned NPC's temporary form ID differs between games.
        void ShareFrenzy(RE::StaticFunctionTag*, RE::Actor* a_victim, RE::Actor* a_target, float a_damageMult, std::int32_t a_seconds)
        {
            if (!a_victim || IsTemporary(a_victim->GetFormID())) {
                if (a_victim)
                    SKSE::log::info("Eldritch Blood on {:X}: spawned NPC, not shared", a_victim->GetFormID());
                return;
            }
            const RE::FormID target = a_target && !IsTemporary(a_target->GetFormID()) ? a_target->GetFormID() : 0;
            Net::Queue(std::format("{}{:X}|{:X}|{}|{}", Msg::kFrenzy, a_victim->GetFormID(), target, a_damageMult, a_seconds));
        }

        bool ReadyForFrenzy(RE::Actor* a_actor, bool a_needsProcess)
        {
            if (!a_actor || !a_actor->Is3DLoaded() || a_actor->IsDead())
                return false;
            if (!a_needsProcess)
                return true;
            const auto process = a_actor->GetActorRuntimeData().currentProcess;
            return process && process->InHighProcess();
        }

        // Applies every pending frenzy whose actors are ready here, each once, for the time it has left.
        void ApplyFrenzies()
        {
            const auto now = NowMs();
            std::erase_if(g_frenzies, [now](const PendingFrenzy& a_frenzy) {
                if (now >= a_frenzy.endMs)
                    return true;
                const auto victim = RE::TESForm::LookupByID<RE::Actor>(a_frenzy.victim);
                if (victim && victim->IsDead())
                    return true;
                const auto found = a_frenzy.target ? RE::TESForm::LookupByID<RE::Actor>(a_frenzy.target) : nullptr;
                const auto target = found && found->IsDead() ? nullptr : found;  // died meanwhile: it picks its own fight
                if (!ReadyForFrenzy(victim, true) || (a_frenzy.target && !found) || (target && !ReadyForFrenzy(target, false)))
                    return false;
                const auto seconds = static_cast<std::int32_t>((a_frenzy.endMs - now + 999) / 1000);
                SKSE::log::info("partner's Eldritch Blood: {:X} turns on {:X} for {} s", a_frenzy.victim, target ? target->GetFormID() : 0, seconds);
                Papyrus::Call("FrenzyFromPartner", RE::MakeFunctionArguments(static_cast<RE::Actor*>(victim), static_cast<RE::Actor*>(target), static_cast<float>(a_frenzy.mult), static_cast<std::int32_t>(seconds)));
                return true;
            });
        }

        void SlowTimeHere(bool a_start)
        {
            Papyrus::Call("SlowTimeWithParty", RE::MakeFunctionArguments(static_cast<bool>(a_start)));
        }

        // After partners' slowdowns were removed from g_slowTimeBy: with none left, time runs normally here again.
        void SlowdownsEnded(std::string_view a_why)
        {
            g_slowedByParty = !g_slowTimeBy.empty();
            if (g_slowTimeBy.empty()) {
                SKSE::log::info("{}: time runs normally here again", a_why);
                SlowTimeHere(false);
            }
        }

        // A scene or meditation holds this player (controls off): pulling them out would break it.
        bool HeldByScene()
        {
            const auto controls = RE::ControlMap::GetSingleton();
            return controls && (!controls->IsMovementControlsEnabled() || !controls->IsMenuControlsEnabled());
        }

        // Music a broken sequence left behind (scripts add music types and only their own ending removes them, and the
        // game keeps them in the save): remove everything queued; the game then picks the music for where you are.
        // The queue holds the engine's music interface: only entries the game's own type information confirms as music
        // type forms are used, and only their form IDs go to Papyrus (never a pointer from the queue).
        void ClearMusic()
        {
            const auto manager = RE::BSMusicManager::GetSingleton();
            if (!manager)
                return;
            std::vector<RE::FormID> queued;
            for (const auto type : manager->musicQueue) {
                const auto music = type ? skyrim_cast<RE::BGSMusicType*>(type) : nullptr;
                if (music && RE::TESForm::LookupByID<RE::BGSMusicType>(music->GetFormID()) == music)
                    queued.push_back(music->GetFormID());
            }
            for (const auto id : queued)
                Papyrus::Call("RemoveMusic", RE::MakeFunctionArguments(static_cast<std::int32_t>(id)));
            SKSE::log::info("unstuck: removed {} of {} queued music entries", queued.size(), manager->musicQueue.size());
        }

        // Screen effects a broken sequence left behind: scripts apply image space modifiers and only their own ending removes
        // them (MQ05's red knockout tint TG05SequenceImod, MQ06's looping High One vision, a fade to white or black held
        // forever). Stops every one, except those a magic effect on the player shows, which come back with the effect anyway
        // or end with it. Papyrus puts back the ones EnderalAllTogether drives from scripts (the Overwhelming Arcane Fever
        // screen). Main thread.
        void ClearScreenEffects()
        {
            const auto data = RE::TESDataHandler::GetSingleton();
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!data || !player)
                return;
            std::set<RE::TESImageSpaceModifier*> keep;
            if (const auto target = player->AsMagicTarget())
                if (const auto effects = target->GetActiveEffectList())
                    for (const auto effect : *effects)
                        if (effect && !effect->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled))
                            if (const auto base = effect->GetBaseObject(); base && base->data.imageSpaceMod)
                                keep.insert(base->data.imageSpaceMod);
            std::size_t stopped = 0;
            for (const auto imod : data->GetFormArray<RE::TESImageSpaceModifier>()) {
                if (!imod || keep.contains(imod))
                    continue;
                RE::ImageSpaceModifierInstanceForm::Stop(imod);
                ++stopped;
            }
            RE::ImageSpaceModifierInstanceForm::StopCrossFade(0.0f);
            SKSE::log::info("unstuck: stopped {} screen effects ({} kept: a magic effect on the player shows them)", stopped, keep.size());
        }

        // Guards that won't stop fighting over a bounty, and won't talk so it could be paid (in co-op the guard's AI may run
        // in another player's game, which never offers you the arrest dialogue): surrender to them. Only bounties with the
        // crime faction of someone actually fighting you here, so a bandit fight never touches an old bounty elsewhere;
        // Papyrus clears it (free: in co-op such bounties are mostly the mod's fault) and calls the guards off.
        void Surrender()
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto lists = RE::ProcessLists::GetSingleton();
            if (!player || !lists || !player->IsInCombat() || NowMs() < g_surrenderUntil)
                return;
            std::set<RE::FormID> owed;
            lists->ForEachHighActor([&](RE::Actor* a_actor) {
                if (a_actor && a_actor != player && !a_actor->IsDead() && a_actor->IsInCombat() && a_actor->IsHostileToActor(player)) {
                    const auto faction = a_actor->GetCrimeFaction();
                    if (faction && player->GetViolentCrimeGoldValue(faction) + player->GetNonViolentCrimeGoldValue(faction) > 0)
                        owed.insert(faction->GetFormID());
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (owed.empty())
                return;
            g_surrenderUntil = NowMs() + 3000;
            for (const auto id : owed)
                Papyrus::Call("PayBounty", RE::MakeFunctionArguments(static_cast<std::int32_t>(id)));
            SKSE::log::info("unstuck: surrendering to {} guard faction(s)", owed.size());
        }

        // Moves this player to g_arrival once they're free (see Arrival). Main thread.
        void TryArrive()
        {
            if (!g_arrival)
                return;
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto ui = RE::UI::GetSingleton();
            if (!player || !ui)
                return;
            // Skyrim Together unpauses the inventory, container, magic and other menus (GameIsPaused is false then): name
            // them. A loading screen or the main menu: wait for the game to be in the world again.
            static constexpr std::string_view kBusyMenus[] = { "Loading Menu", "Main Menu", "Dialogue Menu", "TweenMenu", "MagicMenu",
                "StatsMenu", "InventoryMenu", "MessageBoxMenu", "ContainerMenu", "FavoritesMenu", "Tutorial Menu", "Console", "BarterMenu",
                "GiftMenu", "Book Menu", "Crafting Menu", "Lockpicking Menu", "MapMenu", "Journal Menu", "Sleep/Wait Menu", "Training Menu",
                "STR Party Dialogue Menu" };

            const auto state = player->AsActorState();
            const bool busy = ui->GameIsPaused() ||
                std::ranges::any_of(kBusyMenus, [ui](std::string_view a_menu) { return ui->IsMenuOpen(a_menu); }) ||
                player->IsOnMount() || (state && state->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) ||
                player->IsDead() || (state && state->IsBleedingOut());  // down: follow once back up
            if (busy) {
                if (NowMs() > g_arrival->untilMs) {
                    SKSE::log::info("partner's travel to {:X}: still in a menu, a conversation, furniture, on a horse or down after 30 s, staying",
                        g_arrival->marker);
                    g_arrival.reset();
                }
                return;
            }
            const auto arrival = *std::exchange(g_arrival, std::nullopt);
            if (HeldByScene()) {
                SKSE::log::info("partner's travel to {:X}: a scene or meditation took this player meanwhile, staying", arrival.marker);
                return;
            }
            if (const auto marker = arrival.marker && !IsTemporary(arrival.marker) ? RE::TESForm::LookupByID<RE::TESObjectREFR>(arrival.marker) : nullptr) {
                SKSE::log::info("partner travelled: following to {:X}", arrival.marker);
                player->MoveTo(marker);
                return;
            }
            if (!arrival.hasPlace) {
                SKSE::log::warn("partner travelled to {:X}, which isn't loaded here, and sent no place to go instead: staying", arrival.marker);
                return;
            }
            RE::TESObjectCELL* cell = nullptr;
            RE::TESWorldSpace* world = nullptr;
            if (arrival.world) {
                world = RE::TESForm::LookupByID<RE::TESWorldSpace>(arrival.world);
                // Exterior cells are made when they're needed: the one under the position, from the worldspace's grid.
                if (world)
                    cell = world->LoadCell(static_cast<std::int16_t>(std::floor(arrival.position.x / 4096.0f)),
                        static_cast<std::int16_t>(std::floor(arrival.position.y / 4096.0f)));
            } else {
                cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(arrival.cell);
            }
            if (!cell) {
                SKSE::log::warn("partner travelled to {:X}: neither it nor its cell {:X} (worldspace {:X}) is here, staying", arrival.marker,
                    arrival.cell, arrival.world);
                return;
            }
            SKSE::log::info("partner travelled to {:X}, not loaded here: following to cell {:X} at ({:.0f}, {:.0f}, {:.0f})", arrival.marker,
                cell->GetFormID(), arrival.position.x, arrival.position.y, arrival.position.z);
            // TESObjectREFR::MoveTo_Impl (private in CommonLib): what Papyrus MoveTo ends in. The player's own handle as the
            // target, as CommonLib's MoveToNearestNavmeshLocation does.
            using MoveTo_t = void (*)(RE::TESObjectREFR*, const RE::ObjectRefHandle&, RE::TESObjectCELL*, RE::TESWorldSpace*, const RE::NiPoint3&,
                const RE::NiPoint3&);
            static REL::Relocation<MoveTo_t> moveTo{ RELOCATION_ID(56227, 56626) };
            moveTo(player, player->CreateRefHandle(), cell, world, arrival.position, RE::NiPoint3(0.0f, 0.0f, arrival.angleZ));
        }

        // ---- messages from the party (Apply) ----
        // B|victim|target|mult|seconds: a partner's Eldritch Blood.
        void ReceiveFrenzy(std::string_view a_message)
        {
            const auto   parts = Split(Msg::Body(a_message, Msg::kFrenzy), '|');
            RE::FormID   victimId = 0, targetId = 0;
            float        mult = 0.0f;
            std::int32_t seconds = 0;
            if (parts.size() != 4 || !ParseNumber(parts[0], victimId, 16) || !ParseNumber(parts[1], targetId, 16) ||
                !ParseNumber(parts[2], mult) || mult < 0.0f || !ParseNumber(parts[3], seconds))
                return;
            if (seconds <= 0 || !victimId || IsTemporary(victimId))  // the victim needn't be in memory here yet
                return;
            if (IsTemporary(targetId))
                targetId = 0;  // whoever it fights
            std::erase_if(g_frenzies, [victimId](const PendingFrenzy& a_frenzy) { return a_frenzy.victim == victimId; });  // a newer cast replaces it
            g_frenzies.push_back({ victimId, targetId, mult, NowMs() + static_cast<std::int64_t>((std::min)(seconds, 600)) * 1000 });
            ApplyFrenzies();  // right away when everything is here
        }

        // E|1|ms: a partner's Eye of the Storm started.
        void ReceiveSlowTimeStart(std::uint32_t a_sender, std::string_view a_ms)
        {
            std::int64_t ms = 0;
            if (!ParseNumber(a_ms, ms))
                return;
            // Only a backstop for a lost end message: the talent's own timer runs in slowed time, so its real length can be
            // several times ms. The caster leaving the party ends it too (OnPeerLeft).
            g_slowTimeBy[a_sender] = NowMs() + (std::min)((std::clamp)(ms, std::int64_t{ 0 }, kMaxSlowTimeMs) * 4 + kSlowTimeGraceMs, kMaxSlowTimeMs);
            g_slowedByParty = true;
            SKSE::log::info("{}'s Eye of the Storm: slowing time here for {} ms", a_sender, ms);
            SlowTimeHere(true);
        }

        // E|0: a partner's Eye of the Storm ended.
        void ReceiveSlowTimeEnd(std::uint32_t a_sender)
        {
            if (g_slowTimeBy.erase(a_sender))
                SlowdownsEnded(std::format("{}'s Eye of the Storm ended", a_sender));
        }

        // T|marker, or T|marker|cell|worldspace|x|y|z|angle z: a partner travelled (ShareTravel).
        void ReceiveTravel(std::string_view a_message)
        {
            const auto parts = Split(Msg::Body(a_message, Msg::kTravel), '|');
            const auto hex = [](std::string_view a_text, RE::FormID& a_out) { return ParseNumber(a_text, a_out, 16); };
            const auto number = [](std::string_view a_text, float& a_out) { return ParseNumber(a_text, a_out); };
            Arrival    arrival;
            if ((parts.size() != 1 && parts.size() != 7) || !hex(parts[0], arrival.marker))
                return;
            arrival.hasPlace = parts.size() == 7 && hex(parts[1], arrival.cell) && hex(parts[2], arrival.world) &&
                number(parts[3], arrival.position.x) && number(parts[4], arrival.position.y) &&
                number(parts[5], arrival.position.z) && number(parts[6], arrival.angleZ) && (arrival.cell || arrival.world);
            if (HeldByScene()) {
                SKSE::log::info("partner travelled to {:X}, but this player is in a scene (controls off): staying", arrival.marker);
                return;
            }
            arrival.untilMs = NowMs() + kArriveWaitMs;
            if (g_arrival)
                SKSE::log::info("partner travelled again before this player could follow: going to the newer place");
            g_arrival = arrival;
            TryArrive();  // usually right away, in this frame
        }
    }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        // Thread-safe natives are callable from tasklets: scripts don't wait a frame for each call.
        // Queue() is locked, the flags read here are atomics or immutable form data.
        constexpr bool kFast = true;
        const auto     kScript = Papyrus::kScript;
        a_vm->RegisterFunction("InCoop", kScript, InCoop, kFast);
        a_vm->RegisterFunction("ShareRelease", kScript, ShareRelease, kFast);
        a_vm->RegisterFunction("ShareTravel", kScript, ShareTravel, kFast);
        a_vm->RegisterFunction("ShareMountReset", kScript, ShareMountReset, kFast);
        a_vm->RegisterFunction("ShareSlowTime", kScript, ShareSlowTime, kFast);
        a_vm->RegisterFunction("IsOtherPlayer", kScript, IsOtherPlayerNative, kFast);
        a_vm->RegisterFunction("ShareFrenzy", kScript, ShareFrenzy, kFast);
        a_vm->RegisterFunction("IsSlowedByParty", kScript, IsSlowedByParty, kFast);
        a_vm->RegisterFunction("IsSlowingParty", kScript, IsSlowingParty, kFast);
        a_vm->RegisterFunction("IsDesignatedPlayer", kScript, IsDesignatedPlayer, kFast);  // a snapshot, see Net
        a_vm->RegisterFunction("ShareSceneStep", kScript, ShareSceneStep, kFast);
        a_vm->RegisterFunction("ClaimSceneStep", kScript, ClaimSceneStep, kFast);
        return true;
    }

    void Unstuck()
    {
        ClearScreenEffects();  // before the script: it puts back the screens EnderalAllTogether drives itself
        RunRelease("Unstuck");
        ClearMusic();
        Surrender();
        ResetOtherPlayers();  // a partner stuck in an animation on this game (Myrad flight)
    }

    void OnPeerLeft(std::uint32_t a_player)
    {
        if (g_slowTimeBy.erase(a_player))
            SlowdownsEnded(std::format("{} left with their Eye of the Storm running", a_player));
    }

    void OnGameUnloaded()
    {
        {
            std::scoped_lock l(g_stepLock);
            g_claimedSteps.clear();
        }
        g_slowTimeBy.clear();
        g_slowedByParty = false;
        g_slowingParty = false;
        g_mountResets.clear();
        g_frenzies.clear();
        g_playerWasDown = false;
        g_loggedKillMove = false;
        g_arrival.reset();
        g_quietUntil = 0;
        g_surrenderUntil = 0;
    }

    void Apply(std::uint32_t a_sender, std::string_view a_message)
    {
        if (a_message.starts_with(Msg::kFrenzy)) {
            ReceiveFrenzy(a_message);
        } else if (a_message.starts_with(Msg::kSlowTime)) {
            const auto body = Msg::Body(a_message, Msg::kSlowTime);
            if (body.starts_with("1|"))
                ReceiveSlowTimeStart(a_sender, body.substr(2));
            else if (body == "0")
                ReceiveSlowTimeEnd(a_sender);
        } else if (a_message.starts_with(Msg::kMountReset)) {
            SKSE::log::info("partner's Myrad flight ended: resetting their animation here");
            ScheduleMountResets();
        } else if (a_message.starts_with(Msg::kRelease)) {
            SKSE::log::info("partner released from a scene: releasing here too");
            RunRelease("Release");
        } else if (a_message.starts_with(Msg::kTravel)) {
            ReceiveTravel(a_message);
        } else if (a_message.starts_with(Msg::kSceneStep)) {
            if (const auto step = Msg::Body(a_message, Msg::kSceneStep); !step.empty()) {
                SKSE::log::info("partner's scene step {}: handed to the scripts", step);
                Papyrus::Call("OnPartySceneStep", RE::MakeFunctionArguments(RE::BSFixedString(std::string(step))));
            }
        }
    }

    void Tick()
    {
        TryArrive();  // a partner's travel waiting for this player to leave a menu or furniture
        // Skyrim Together brings a downed player back from a bleedout instead of loading a save (the player is never
        // really dead), and effects such as the Overwhelming Arcane Fever screen don't survive that: Papyrus puts them back.
        if (const auto player = RE::PlayerCharacter::GetSingleton()) {
            const auto state = player->AsActorState();
            const bool down = player->IsDead() || (state && state->IsBleedingOut());
            if (down && !g_playerWasDown)
                SKSE::log::info("player went down");
            if (g_playerWasDown && !down) {
                SKSE::log::info("player is back up");
                Papyrus::Call("Respawned", RE::MakeFunctionArguments());
            }
            g_playerWasDown = down;
        }
        // In a party kill moves stay off, whatever a loaded save or a script put back (see kKillMoveGlobal).
        const bool peers = Net::HasPeersSnapshot();
        if (peers) {
            if (const auto killMove = RE::TESForm::LookupByID<RE::TESGlobal>(kKillMoveGlobal); killMove && killMove->value != 0.0f) {
                if (!std::exchange(g_loggedKillMove, true))
                    SKSE::log::info("kill moves were on ({}) in a party: turned off again", killMove->value);
                killMove->value = 0.0f;
            }
        }
        if (!g_frenzies.empty()) {
            if (peers)
                ApplyFrenzies();
            else
                g_frenzies.clear();  // left the party
        }
        const auto now = NowMs();
        if (std::erase_if(g_slowTimeBy, [now](const auto& a_entry) { return now > a_entry.second; }))
            SlowdownsEnded("partner's Eye of the Storm: no end received");
        if (g_mountResets.empty())
            return;
        if (std::erase_if(g_mountResets, [now](std::int64_t a_at) { return a_at <= now; }))
            ResetOtherPlayers();
    }
}
