Scriptname _SAG_PlayCards_MainScript extends Quest  

;=====================================================================================
;                                       FUNCTIONS                                        
;=====================================================================================

Function OpenCardInterface(_00E_TavernGames_GamlingTableSC objGamblingTableRef)

    objGamblingTable = objGamblingTableRef
    s_chargeninitialtext = Game.GetGameSettingString("sCharGenControlsDisabled")
    Game.SetGameSettingString("sCharGenControlsDisabled","")
    initialFurn = PlayerRef.GetFurnitureReference()
    Game.DisablePlayerControls(abMovement = true, abFighting = true, abCamSwitch =true, abLooking = true, abSneaking = true, abMenu = false, abActivate = true, abJournalTabs = false, aiDisablePOVType =  0)
    Game.ForceFirstPerson()
    Commentator.GetActorBase().SetVoiceType((Opponent.GetReference() as Actor).GetVoiceType())
    Commentator.SetName(Opponent.GetReference().GetDisplayName())
    Commentator.SetDisplayName(Opponent.GetReference().GetDisplayName(), true)
    Game.SetInChargen(abDisableSaving = true, abDisableWaiting = true, abShowControlsDisabledMessage = true)
    PlayerPosition.MoveTo(PlayerRef)
    Utility.Wait(0.3)
    PlayerRef.MoveTo(Cameraman)
    
    if Opponent.GetReference().IsDisabled()
        Opponent.GetReference().Enable()
    endif
    
    EATHostStart(EAT_CARDS, Opponent.GetReference()) ; EAT: party members can watch
    Commentator.Say(GenericDialogue_Gambling_StartGameTopic)
    
    Utility.Wait(5)
    EATHostClear() ; the next round starts with an empty table
    PlayCards()
    
EndFunction

Function PlayCards()
    Step01()
EndFunction

int Function Step01() ; place your bet
    iEATStartGold = PlayerRef.GetItemCount(Gold001)
    ; need to calculate the max bet first
    if Opponent.GetReference().GetItemCount(Gold001) > PlayerRef.GetItemCount(Gold001)
        MaxBet = (PlayerRef.GetItemCount(Gold001))/2
    elseif Opponent.GetReference().GetItemCount(Gold001) < PlayerRef.GetItemCount(Gold001)
        MaxBet = (Opponent.GetReference().GetItemCount(Gold001))/2
    else
        MaxBet = (PlayerRef.GetItemCount(Gold001))/2
    endif
	
	if EnderalFunctions.TextInputEnabled()
		PlayerBet = (((self as QUEST) as FORM) as UILIB_1).ShowTextInput(PlaceYourBet .GetName()+MaxBet, MaxBet) as int
	else
		float fPrevValue = PlayerRef.GetActorValue("Variable08")
		PlayerRef.SetActorValue("Variable08", MaxBet)
		int iBet = _SAG_SelectBetMessage.Show()
		PlayerRef.SetActorValue("Variable08", fPrevValue)
		
		if iBet == 0
			PlayerBet = 50
		elseif iBet == 1
			PlayerBet = 100
		elseif iBet == 2
			PlayerBet = 200
		elseif iBet == 3
			PlayerBet = 350
		elseif iBet == 4
			PlayerBet = 500
		elseif iBet == 5
			PlayerBet = 750
		elseif iBet == 6
			PlayerBet = 1000
		else
			PlayerBet = 0
		endif
	endif
	
    if PlayerBet <= 0
		FinishGameAndClearUp()
	elseif PlayerBet > MaxBet
		Return Step01() ; EAT: the bet asked again is the bet
	else
    PlayerPurse.EnableNoWait(true)
    OpponentBet = utility.RandomInt(PlayerBet +(-3) , PlayerBet +5)
    if OpponentBet <= 0
        OpponentBet = PlayerBet
    endif
    GlobalBet = OpponentBet + PlayerBet
    EATHostShow(10, 0)
    EATHostShow(11, 0)
    EATHostStep(1, PlayerBet, OpponentBet)
    BetMessage.Show(PlayerBet, OpponentBet, GlobalBet)
    EnemyPurse.EnableNoWait(true)
    RegisterForKey(14)
    RegisterForKey(271) 
	_00E_HelpMessage.Show(Helps, 4)
    Step02()
    Return PlayerBet
	endif
EndFunction

Function Step02() ; take player's cards
    PCardLeft = Utility.RandomInt(0, 9)
    PCardMiddle = Utility.RandomInt(0, 9)
    PCardRight = Utility.RandomInt(0, 9)
    totalplayer = 3 + PCardLeft + PCardMiddle + PCardRight
    int BoostPrice = (PlayerBet*45)/100
    Utility.Wait(2.0)
    CardFlip.Play(PlayerRef)
    PlayersLeft[PCardLeft].EnableNoWait(true)
    EATHostShow(0, PCardLeft)
    Utility.Wait(2)
    CardFlip.Play(PlayerRef)
    PlayersRight[PCardRight].EnableNoWait(true)
    EATHostShow(2, PCardRight)
    Utility.Wait(2)
    CardFlip.Play(PlayerRef)
    PlayersMiddle[PCardMiddle].EnableNoWait(true)
    EATHostShow(1, PCardMiddle)
    Utility.Wait(2)
    RegisterForKey(46)
    RegisterForKey(280)
	_00E_HelpMessage.Show(PressToCheatNow, 4)
    Utility.Wait(4.0)
    UnregisterforKey(46)
    UnregisterforKey(280)
	;incase the player was detected
	while bInCheatAttempt == true
		Utility.Wait(0.1)
	endwhile
	totalplayer = 3 + PCardLeft + PCardMiddle + PCardRight
	EATHostStep(2, totalplayer, 0)
	PlayerScore.Show(totalplayer)
    int choicedices = ThrowDices.Show(BoostPrice)
    if ChoiceDices == 0
        _00E_TavernGames_DiceRollM.Play(PlayerRef)
        Utility.Wait(0.75)
        int Dices = Utility.RandomInt(2, 12)
        PlayerDice01 = Utility.RandomInt(1,6)
        PlayerDice02 = Utility.RandomInt(1,6)
        Dices = PlayerDice01 +PlayerDice02
        PlayerDiceGroup01[PlayerDice01+(-1)].Enable(true)
        PlayerDiceGroup02[PlayerDice02+(-1)].Enable(true)
		totalplayer = totalplayer + Dices
		EATHostShow(6, PlayerDice01 - 1)
		EATHostShow(7, PlayerDice02 - 1)
		EATHostStep(3, Dices, totalplayer)
        PlayerRef.RemoveItem(Gold001, BoostPrice, false, Opponent.GetReference())
        DicesResult.Show(Dices, totalplayer)
    endif
	_00E_HelpMessage.Show(Helps, 4)
    Step03()
EndFunction

Function Step03() ; take opponent's cards
    Utility.Wait(1.5)
    ECardLeft = Utility.RandomInt(0, 9)
    ECardRight = Utility.RandomInt(0, 9)
    ECardMiddle = Utility.RandomInt(0, 9)
    totalEnemy = 3 + ECardLeft + EcardRight + EcardMiddle
    int EBoostPrice = (OpponentBet*45)/100
    int EnemyDices = Utility.RandomInt(2, 12)
    OpponentDice01 = Utility.RandomInt(1,6)
    OpponentDice02 = Utility.RandomInt(1,6)
    EnemyDices = OpponentDice01 + OpponentDice02
    CardFlip.Play(PlayerRef)
    EnemyMiddle[ECardMiddle].EnableNoWait(true)
    EATHostShow(4, ECardMiddle)
    Utility.Wait(2)
    CardFlip.Play(PlayerRef)
    EnemyRight[ECardRight].EnableNoWait(true)
    EATHostShow(5, ECardRight)
    Utility.Wait(2)
    CardFlip.Play(PlayerRef)
    EnemyLeft[ECardLeft].EnableNoWait(true)
    EATHostShow(3, ECardLeft)
    Utility.Wait(2.0)
    if totalEnemy > totalplayer
		EATHostStep(6, totalEnemy, 0)
		EnemyResult.Show(totalEnemy)
	elseif totalEnemy + 11 >= totalplayer
        _00E_TavernGames_DiceRollM.Play(PlayerRef)
        Utility.Wait(0.75)
        OpponentDiceGroup01[OpponentDice01+(-1)].Enable(true)
        OpponentDiceGroup02[OpponentDice02+(-1)].Enable(true)
        EATHostShow(8, OpponentDice01 - 1)
        EATHostShow(9, OpponentDice02 - 1)
        EATHostStep(7, EnemyDices, totalEnemy + EnemyDices)
        EnemyDicesResult.Show(totalEnemy, EnemyDices, EBoostPrice)
        Opponent.GetReference().RemoveItem(Gold001, EBoostPrice, false, PlayerRef)
		totalEnemy = totalEnemy + EnemyDices
    else
        EATHostStep(6, totalEnemy, 0)
        EnemyResult.Show(totalEnemy)
    endif
	_00E_HelpMessage.Show(Helps, 3)
    Step04()
EndFunction


Function Step04() ; check who won

    if totalEnemy > totalPlayer
        EnemyWon.Show(totalplayer, totalEnemy, GlobalBet)
        PlayerRef.RemoveItem(Gold001, PlayerBet, false, Opponent.GetReference())
        LostGames.Value += 1
        LostBets.Value += GlobalBet
        Commentator.Say(GenericDialogue_Gambling_PlayerLostTopic)
        Utility.Wait(4)
    elseif totalEnemy < totalPlayer
        Victory.Add()
        PlayerWon.Show(totalplayer, totalEnemy, GlobalBet)
        Opponent.GetReference().RemoveItem(Gold001, OpponentBet, false, PlayerRef)
        WonGames.Value += 1
        WonBets.Value += GlobalBet
        Commentator.Say(GenericDialogue_Gambling_PlayerWonTopic)
		
		If Wongames.GetValueInt() == 10
			Steam.UnlockAchievement("END_CARDSHARK_01")
		EndIf
		
        Utility.Wait(4)
    elseif totalEnemy == totalPlayer
        NoOneWon.Show(totalplayer, totalEnemy)  
        ExAequo.Value += 1
        Commentator.Say(GenericDialogue_Gambling_PlayerWonTopic)
        Utility.Wait(4)
    endif

    EATHostResult(PlayerRef.GetItemCount(Gold001) - iEATStartGold)
    if PlayerRef.GetItemCount(Gold001) >= 10 && Opponent.GetReference().GetItemCount(Gold001) >= 10
    
        int PlayAgainCHoice = PlayAgain.Show(PlayerRef.GetItemCount(Gold001),Opponent.GetReference().GetItemCount(Gold001) )
        
        if PlayAgainChoice == 0
            ResetGame()
        else
            FinishGameAndClearUp()
        endif

    else
        FinishGameNoGold()
    EndIf
EndFunction

Function FinishGameNoGold()

    if Opponent.GetReference().GetItemCount(GOld001) < 10
        OpponentNoMoreGold.Show()
    endif
    
    OpponentShoutThief.Clear()
    UnregisterForKey(14)
    UnregisterForKey(271)
    punishment = 0
    
    if Opponent.GetReference().IsDisabled()
        Opponent.GetReference().Enable()
    endif
    
	if PlayerDice01 > 0 
		PlayerDiceGroup01[PlayerDice01+(-1)].Disable(false)
	endif
	
	if PlayerDice02 > 0
		PlayerDiceGroup02[PlayerDice02+(-1)].Disable(false)
	endif
	
	if OpponentDice01 > 0
		OpponentDiceGroup01[OpponentDice01+(-1)].Disable(false)
	endif
	
	if OpponentDice02 > 0
		OpponentDiceGroup02[OpponentDice02+(-1)].Disable(false)
	endif
	
    PlayersLeft[PCardLeft].Disable(FALSE)
    PlayersRight[PCardRight].Disable(false)
    PlayersMiddle[PCardMiddle].Disable(false)
    EnemyLeft[ECardLeft].Disable(false)
    EnemyRight[ECardRight].Disable(false)
    EnemyMiddle[ECardMiddle].Disable(false)
    EnemyPurse.Disable(false)
    PlayerPurse.Disable(false)
    Opponent.Clear()
    Victory.Remove()
    playerbet = 0
    opponentbet = 0
    globalbet = 0
    totalplayer = 0
    totalenemy = 0
    
    Utility.Wait(2.0)
        if initialFurn != none
            PlayerRef.MoveTo(initialFurn)
        else
            PlayerRef.MoveTo(PlayerPosition)
        endif
    EATHostEnd()
    Game.EnablePlayerControls()
    Game.SetGameSettingString("sCharGenControlsDisabled", s_chargeninitialtext)
    Game.SetInChargen(abDisableSaving = false, abDisableWaiting = true, abShowControlsDisabledMessage = false)
    objGamblingTable.SendGameFinishedEvent()
    
EndFunction

Function ResetGame()

    OpponentShoutThief.Clear()
    punishment = 0
    if Opponent.GetReference().IsDisabled()
        Opponent.GetReference().Enable()
    endif
	
	if PlayerDice01 > 0 
		PlayerDiceGroup01[PlayerDice01+(-1)].Disable(false)
	endif
	
	if PlayerDice02 > 0
		PlayerDiceGroup02[PlayerDice02+(-1)].Disable(false)
	endif
	
	if OpponentDice01 > 0
		OpponentDiceGroup01[OpponentDice01+(-1)].Disable(false)
	endif
	
	if OpponentDice02 > 0
		OpponentDiceGroup02[OpponentDice02+(-1)].Disable(false)
	endif
	
    PlayersLeft[PCardLeft].Disable(FALSE)
    PlayersRight[PCardRight].Disable(false)
    PlayersMiddle[PCardMiddle].Disable(false)
    EnemyLeft[ECardLeft].Disable(false)
    EnemyRight[ECardRight].Disable(false)
    EnemyMiddle[ECardMiddle].Disable(false)
    EnemyPurse.Disable(false)
    PlayerPurse.Disable(false)
    Victory.Remove()
    playerbet = 0
    opponentbet = 0
    globalbet = 0
    totalplayer = 0
    totalenemy = 0
    EATHostClear() ; the next round starts with an empty table
    PlayCards()

EndFunction

Function FinishGameAndClearUp()

    OpponentShoutThief.Clear()
    UnregisterForKey(14)
    UnregisterForKey(271)
            
    punishment = 0
    
    if Opponent.GetReference().IsDisabled()
        Opponent.GetReference().Enable()
    endif
    
	if PlayerDice01 > 0 
		PlayerDiceGroup01[PlayerDice01+(-1)].Disable(false)
	endif
	
	if PlayerDice02 > 0
		PlayerDiceGroup02[PlayerDice02+(-1)].Disable(false)
	endif
	
	if OpponentDice01 > 0
		OpponentDiceGroup01[OpponentDice01+(-1)].Disable(false)
	endif
	
	if OpponentDice02 > 0
		OpponentDiceGroup02[OpponentDice02+(-1)].Disable(false)
	endif
	
    PlayersLeft[PCardLeft].Disable(FALSE)
    PlayersRight[PCardRight].Disable(false)
    PlayersMiddle[PCardMiddle].Disable(false)
    EnemyLeft[ECardLeft].Disable(false)
    EnemyRight[ECardRight].Disable(false)
    EnemyMiddle[ECardMiddle].Disable(false)
    EnemyPurse.Disable(false)
    PlayerPurse.Disable(false)
    Opponent.Clear()
    Victory.Remove()
    playerbet = 0
    opponentbet = 0
    globalbet = 0
    totalplayer = 0
    totalenemy = 0
    
    ; Utility.Wait(2.0)
        if initialFurn != none
            PlayerRef.MoveTo(initialFurn)
        else
            PlayerRef.MoveTo(PlayerPosition)
        endif
        
    EATHostEnd()
    Game.EnablePlayerControls()
    Game.SetGameSettingString("sCharGenControlsDisabled", s_chargeninitialtext)
    Game.SetInChargen(abDisableSaving = false, abDisableWaiting = true, abShowControlsDisabledMessage = false)
    objGamblingTable.SendGameFinishedEvent()
    
    
EndFunction

Event OnKeyDown(int control)
    if !UI.IsMenuOpen("MessageBoxMenu")
        if control == 14 || control == 271
            Stats.Show(playerbet, OpponentBet, GlobalBet, totalplayer, totalenemy)
        elseif control == 46 || control == 280
            AttemptToCheat()
        endif
    endif
EndEvent

Function AttemptToCheat()
	bInCheatAttempt = true
	UnregisterforKey(46)
    UnregisterforKey(280)
	
	Int[] iNums = new Int[3]
	iNums[0] = PCardLeft
	iNums[1] = PCardMiddle
	iNums[2] = PCardRight
 
	Int index = iNums.Length
	Int iLowestValue = 9
	int iLowestCard
 
	While index
		index -= 1
		Int CurrentValue = iNums[index]
		if CurrentValue < iLowestValue
			iLowestValue = CurrentValue
			iLowestCard = index
		endif
	EndWhile
	
	;Debug.Notification("Lowest Value: " + (iLowestValue+1) + ", Lowest Card: " + (iLowestCard+1))
	
	if iLowestCard == 0
		PCardLeftBeforeCheat = PCardLeft
		PlayersLeft[PCardLeft].Disable(true)
		PCardLeft = 9
		EATHostShow(0, 9)
		PlayersLeft[PCardLeft].Enable(true)
		ReplacedCard = 1
		CalculateIfDetected()
	elseif iLowestCard == 1
		PCardMiddleBeforeCheat = PCardMiddle
		PlayersMiddle[PCardMiddle].Disable(true)
		PCardMiddle = 9
		EATHostShow(1, 9)
		PlayersMiddle[PCardMiddle].Enable(true)
		ReplacedCard = 2
		CalculateIfDetected()
	elseif iLowestCard == 2
		PCardRightBeforeCheat = PCardRight
		PlayersRight[PCardRight].Disable(true)
		PCardRight = 9
		EATHostShow(2, 9)
		PlayersRight[PCardRight].Enable(true)
		ReplacedCard = 3
		CalculateIfDetected()
	elseif iLowestValue == 9
		AllCardsOptimized.Show()
	endif
	
	iLowestValue = 9
	bInCheatAttempt = false
EndFunction

Function CalculateIfDetected()

	float DetectionChance = Utility.RandomFloat(25.0, 110.0)
	if PlayerRef.GetActorValue("Pickpocket")+ (-15.0) <= DetectionChance
		Punishment = (OpponentBet*40)/100
		OpponentBet -= Punishment
		GlobalBet -= Punishment
		_00E_TavernGames_GetCaughtM.Play(PlayerREF)
		_00E_TavernGames_CaughtCheatingImod.Apply()
		EATHostStep(4, Punishment, 0)
		Caught.Show(Punishment)
        if ReplacedCard == 1
            PlayersLeft[PCardLeft].Disable(true)
            PCardLeft = PCardLeftBeforeCheat
            EATHostShow(0, PCardLeft)
            PlayersLeft[PCardLeft].Enable(true)
        elseif ReplacedCard == 2
            PlayersMiddle[PCardMiddle].Disable(true)
            PCardMiddle = PCardMiddleBeforeCheat
            EATHostShow(1, PCardMiddle)
            PlayersMiddle[PCardMiddle].Enable(true)
        elseif ReplacedCard == 3
            PlayersRight[PCardRight].Disable(true)
            PCardRight = PCardRightBeforeCheat
            EATHostShow(2, PCardRight)
            PlayersRight[PCardRight].Enable(true)
        endif

		Commentator.Say(GenericDialogue_Gambling_PlayerCheatTopic)
    
		Utility.Wait(4) 
        
    EndIf
    If Punishment == 0
    	EATHostStep(5, 0, 0) ; swapped unnoticed
    EndIf
    Return
    
EndFunction

;=====================================================================================
;                                       PROPERTIES                                       
;=====================================================================================

String s_chargeninitialtext

Int TotalEnemy = 0
Int OpponentBet = 0
Int MaxBet = 0
Int Property TotalPlayer = 0 Auto
Int GlobalBet = 0
Int Property PlayerBet = 0 Auto

Int PlayerDice01
Int PlayerDice02

Int ReplacedCard
Int punishment = 0

Int ECardMiddle
Int ECardLeft
Int ECardRight
Int PCardMiddle
Int PCardLeft
Int PCardRight

Int PCardLeftBeforeCheat
Int PCardMiddleBeforeCheat
Int PCardRightBeforeCheat

Int OpponentDice01
Int OpponentDice02

bool bInCheatAttempt = false

ObjectReference initialFurn 

_00E_TavernGames_GamlingTableSC objGamblingTable

Topic Property GenericDialogue_Gambling_StartGameTopic Auto
Topic Property GenericDialogue_Gambling_PlayerLostTopic Auto
Topic Property GenericDialogue_Gambling_PlayerWonTopic Auto
Topic Property GenericDialogue_Gambling_PlayerCheatTopic Auto

Actor Property Commentator Auto
Actor Property PlayerRef Auto

Message Property PlaceYourBet  Auto
Message Property _SAG_SelectBetMessage  Auto  

GlobalVariable Property ExAequo Auto
GlobalVariable Property WonGames  Auto
GlobalVariable Property LostGames Auto
GlobalVariable Property LostBets Auto
GlobalVariable Property WonBets Auto

ReferenceAlias Property OpponentShoutThief Auto
ReferenceAlias Property Opponent Auto

ImageSpaceModifier Property _00E_TavernGames_CaughtCheatingImod Auto

Message Property PlayAgain Auto
Message Property PressToCheatNow Auto
Message Property PlayerScore Auto
Message Property DicesResult Auto
Message Property ThrowDices Auto
Message Property BetMessage Auto
Message Property EnemyDicesResult Auto
Message Property EnemyResult Auto
Message Property OpponentNoMoreGold Auto
Message Property Caught Auto
Message Property Helps Auto
Message Property Stats Auto
Message Property PlayerWon Auto
Message Property EnemyWon Auto
Message Property NoOneWon Auto
Message Property AllCardsOptimized Auto

ObjectReference Property EnemyPurse Auto
ObjectReference Property PlayerPurse Auto
ObjectReference Property PlayerPosition Auto  Hidden
ObjectReference Property Cameraman Auto
ObjectReference Property PlayCards_ThiefShouter Auto

;PLAYER CARDS

ObjectReference[] Property PlayersLeft Auto
ObjectReference[] Property PlayersMiddle Auto
ObjectReference[] Property PlayersRight Auto

; OPPONENT CARDS
ObjectReference[] Property EnemyLeft Auto
ObjectReference[] Property EnemyMiddle Auto
ObjectReference[] Property EnemyRight Auto

ObjectReference[] Property PlayerDiceGroup01 Auto
ObjectReference[] Property PlayerDiceGroup02 Auto

ObjectReference[] Property OpponentDiceGroup01 Auto
ObjectReference[] Property OpponentDiceGroup02 Auto

MusicType Property Victory Auto

Sound Property CardFlip Auto
Sound Property _00E_TavernGames_ThiefShoutM Auto
Sound Property _00E_TavernGames_GetCaughtM Auto
Sound Property _00E_TavernGames_DiceRollM Auto

MiscObject Property Gold001 Auto

ObjectReference Property BeeHive Auto

;=====================================================================================
; EAT: watching a party member's tavern game (Battle of Treomar here, Morala's Dice in
; _SAG_Activ_DiceBlackJackMainsScript). Only the player who sat down plays; the table is locked for the others while
; that game runs (_00E_TavernGames_GamlingTableSC).
; The player's game shares, through EnderalAllTogether.ShareValue:
;   tg:game  1 cards, 2 dice        tg:opp   the opponent's form ID
;   tg:host  a token while a game runs, 0 when it's over
;   tg:beat  a counter every few seconds while it runs, sent by the plugin (scripts don't run while the game's
;            message boxes are open); a crashed or gone player's game unlocks after 20 s
;   tg:g0..  which card, die, coin or purse of each group lies on the table (index + 1, 0 = none)
;   tg:step  what just happened (sequence * 100 + code), with its numbers in tg:n1 and tg:n2 (sent first)
; Those values arrive in the partners' games through EnderalAllTogether.OnShared, which calls EATOnShared here (on
; every game this quest is the hub, for both games). A partner is asked whether to watch: they're then moved to the
; same seat (the camera spot), with controls off, and see the same cards and dice; either way the steps show as
; notifications. While a game runs, both games disable their copy of the other player in the gambling room: two
; players in one seat would push each other out of it (and stand in each other's view).
;=====================================================================================

int Property EAT_CARDS = 1 AutoReadOnly
int Property EAT_DICE = 2 AutoReadOnly
int Property EAT_GROUPS = 12 AutoReadOnly ; tg:g0..g11
float Property EAT_HOST_TIMEOUT = 20.0 AutoReadOnly ; seconds without a beat: the player's game is gone

int iEATStartGold
; this game playing
bool bEATHosting
int iEATHostToken
int iEATSeq
; a partner playing
int iEATPartnerHost
float fEATPartnerBeat
int iEATOfferedHost
bool bEATOffering
bool bEATWatching
int iEATWatchGame
int[] iEATShown
ObjectReference kEATReturn
Actor[] kEATHidden
bool bEATUpdating

Bool Function EATCoop()
	return EnderalAllTogether.IsLoaded() && EnderalAllTogether.InCoop()
EndFunction

_SAG_Activ_DiceBlackJackMainsScript Function EATDice()
	return Game.GetFormFromFile(0x001461F6, "Skyrim.esm") as _SAG_Activ_DiceBlackJackMainsScript ; _SAG_Activ_BlackJackDiceQuest
EndFunction

; ---- the player's game ----

Function EATHostStart(int aiGame, ObjectReference akOpponent)
	If !EATCoop()
		return
	EndIf
	iEATHostToken = Utility.RandomInt(1, 2000000000)
	iEATSeq = EnderalAllTogether.GetSharedValue("tg:step", 0) / 100 ; goes on from the last game: a repeated value isn't sent
	EnderalAllTogether.ShareValue("tg:game", aiGame)
	If akOpponent
		EnderalAllTogether.ShareValue("tg:opp", akOpponent.GetFormID())
	EndIf
	bEATHosting = true
	EATHostClear()
	EnderalAllTogether.ShareValue("tg:host", iEATHostToken) ; the plugin sends the beat while this is set
	EATKeepUpdating()
EndFunction

Function EATHostShow(int aiGroup, int aiIndex)
	If bEATHosting
		EnderalAllTogether.ShareValue("tg:g" + aiGroup, aiIndex + 1)
	EndIf
EndFunction

Function EATHostStep(int aiCode, int aiN1, int aiN2)
	If bEATHosting
		EnderalAllTogether.ShareValue("tg:n1", aiN1)
		EnderalAllTogether.ShareValue("tg:n2", aiN2)
		iEATSeq += 1
		EnderalAllTogether.ShareValue("tg:step", iEATSeq * 100 + aiCode)
	EndIf
EndFunction

; The round's outcome, from the gold the player has now against before the bet. aiBase: 8 cards, 27 dice.
Function EATHostResult(int aiGoldChange, int aiBase = 8)
	If aiGoldChange > 0
		EATHostStep(aiBase, aiGoldChange, 0)
	ElseIf aiGoldChange < 0
		EATHostStep(aiBase + 1, -aiGoldChange, 0)
	Else
		EATHostStep(aiBase + 2, 0, 0)
	EndIf
EndFunction

; The table is cleared (a new round or the end): only groups that show something are sent.
Function EATHostClear()
	If !bEATHosting
		return
	EndIf
	int i = 0
	While i < EAT_GROUPS
		If EnderalAllTogether.GetSharedValue("tg:g" + i, 0) != 0
			EnderalAllTogether.ShareValue("tg:g" + i, 0)
		EndIf
		i += 1
	EndWhile
EndFunction

Function EATHostEnd()
	If !bEATHosting
		return
	EndIf
	EATHostClear()
	bEATHosting = false
	EnderalAllTogether.ShareValue("tg:host", 0)
	EATHideOthers(false)
EndFunction

; ---- the partners' games ----

; True while a party member's game runs at a gambling table: the tables are theirs until it ends.
Bool Function EATPartnerPlaying()
	; Real time starts at 0 with every game launch: a beat from before (a save made while the partner played) is no beat.
	float fNow = Utility.GetCurrentRealTime()
	return iEATPartnerHost != 0 && fNow >= fEATPartnerBeat && fNow - fEATPartnerBeat < EAT_HOST_TIMEOUT
EndFunction

Function EATOnShared(String asKey, int aiValue)
	If asKey == "tg:host"
		iEATPartnerHost = aiValue
		If aiValue != 0
			fEATPartnerBeat = Utility.GetCurrentRealTime()
			EATOffer()
		ElseIf bEATWatching
			EATStopWatching()
		EndIf
	ElseIf asKey == "tg:beat"
		fEATPartnerBeat = Utility.GetCurrentRealTime()
		If iEATPartnerHost == 0 ; joined while the game ran: the start came with the join snapshot, or not at all
			iEATPartnerHost = EnderalAllTogether.GetSharedValue("tg:host", 0)
			EATOffer()
		EndIf
	ElseIf asKey == "tg:step"
		If EATPartnerPlaying()
			EATNotify(aiValue % 100)
		EndIf
	ElseIf StringUtil.Find(asKey, "tg:g") == 0 && asKey != "tg:game" ; tg:g<group>, not the game's own key
		If bEATWatching
			EATMirror(StringUtil.Substring(asKey, 4) as int, aiValue - 1)
		EndIf
	EndIf
EndFunction

Function EATOffer()
	If iEATPartnerHost == 0 || iEATPartnerHost == iEATOfferedHost || bEATOffering || bEATWatching || bEATHosting
		return
	EndIf
	bEATOffering = true
	iEATOfferedHost = iEATPartnerHost
	int iGame = EnderalAllTogether.GetSharedValue("tg:game", 0)
	Message kAsk = Game.GetFormFromFile(0x80E, "EnderalAllTogether.esp") as Message ; _EAT_TavernWatchCardsMSG
	If iGame == EAT_DICE
		kAsk = Game.GetFormFromFile(0x80F, "EnderalAllTogether.esp") as Message ; _EAT_TavernWatchDiceMSG
	EndIf
	; Only when you're free: not fighting, talking, in a menu, a scene or your own game.
	bool bFree = kAsk && (iGame == EAT_CARDS || iGame == EAT_DICE) && Game.IsMovementControlsEnabled() && !PlayerRef.IsInCombat() && !Utility.IsInMenuMode() && !UI.IsMenuOpen("Dialogue Menu") && !UI.IsMenuOpen("STR Party Dialogue Menu") && !PlayerRef.IsOnMount()
	If !bFree
		If iGame == EAT_DICE
			Debug.Notification("Your partner is playing Morala's Dice.")
		Else
			Debug.Notification("Your partner is playing Battle of Treomar.")
		EndIf
	ElseIf kAsk.Show() == 0 && EATPartnerPlaying() && iEATPartnerHost == iEATOfferedHost
		EATStartWatching(iGame)
	EndIf
	bEATOffering = false
EndFunction

Function EATStartWatching(int aiGame)
	ObjectReference kSeat = Cameraman
	If aiGame == EAT_DICE
		kSeat = EATDice().Marker
	EndIf
	If !kSeat
		return
	EndIf
	bEATWatching = true
	iEATWatchGame = aiGame
	iEATShown = new int[12]
	int i = 0
	While i < EAT_GROUPS
		iEATShown[i] = -1
		i += 1
	EndWhile
	kEATReturn = PlayerRef.PlaceAtMe(Game.GetForm(0x0000003B)) ; XMarker: where you're brought back to
	Game.DisablePlayerControls(true, true, true, true, true, false, true, false, 0)
	Game.ForceFirstPerson()
	Game.SetInChargen(true, true, false) ; no saving in the gambling room
	PlayerRef.MoveTo(kSeat)
	If !bEATWatching ; the game ended while you were being seated (EATStopWatching ran too early to bring you back)
		bEATWatching = true
		EATStopWatching()
		return
	EndIf
	; What's already on the table.
	i = 0
	While i < EAT_GROUPS
		EATMirror(i, EnderalAllTogether.GetSharedValue("tg:g" + i, 0) - 1)
		i += 1
	EndWhile
	EATKeepUpdating()
EndFunction

Function EATStopWatching()
	If !bEATWatching
		return
	EndIf
	bEATWatching = false
	int i = 0
	While i < EAT_GROUPS
		EATMirror(i, -1)
		i += 1
	EndWhile
	EATHideOthers(false)
	If kEATReturn
		PlayerRef.MoveTo(kEATReturn)
		kEATReturn.Delete()
		kEATReturn = None
	EndIf
	Game.EnablePlayerControls()
	Game.SetInChargen(false, false, false)
EndFunction

; Shows card/die aiIndex of group aiGroup on this game's table (-1: none), hiding the one shown before.
Function EATMirror(int aiGroup, int aiIndex)
	If !iEATShown || aiGroup < 0 || aiGroup >= EAT_GROUPS || iEATShown[aiGroup] == aiIndex
		return
	EndIf
	ObjectReference kOld = EATTableRef(aiGroup, iEATShown[aiGroup])
	If kOld
		kOld.Disable()
	EndIf
	iEATShown[aiGroup] = aiIndex
	ObjectReference kNew = EATTableRef(aiGroup, aiIndex)
	If kNew
		kNew.Enable(true)
	EndIf
EndFunction

ObjectReference Function EATTableRef(int aiGroup, int aiIndex)
	If aiIndex < 0
		return None
	EndIf
	ObjectReference[] kGroup
	If iEATWatchGame == EAT_DICE
		_SAG_Activ_DiceBlackJackMainsScript kDice = EATDice()
		If aiGroup == 0
			kGroup = kDice.MaxDices
		ElseIf aiGroup == 1
			kGroup = kDice.MaxDices2
		ElseIf aiGroup == 2
			kGroup = kDice.PlayerDice1
		ElseIf aiGroup == 3
			kGroup = kDice.PlayerDice2
		ElseIf aiGroup == 4
			kGroup = kDice.OpponentDice1
		ElseIf aiGroup == 5
			kGroup = kDice.OpponentDice2
		ElseIf aiGroup == 6
			kGroup = kDice.Coin
		EndIf
	ElseIf aiGroup == 0
		kGroup = PlayersLeft
	ElseIf aiGroup == 1
		kGroup = PlayersMiddle
	ElseIf aiGroup == 2
		kGroup = PlayersRight
	ElseIf aiGroup == 3
		kGroup = EnemyLeft
	ElseIf aiGroup == 4
		kGroup = EnemyMiddle
	ElseIf aiGroup == 5
		kGroup = EnemyRight
	ElseIf aiGroup == 6
		kGroup = PlayerDiceGroup01
	ElseIf aiGroup == 7
		kGroup = PlayerDiceGroup02
	ElseIf aiGroup == 8
		kGroup = OpponentDiceGroup01
	ElseIf aiGroup == 9
		kGroup = OpponentDiceGroup02
	ElseIf aiGroup == 10
		return PlayerPurse
	ElseIf aiGroup == 11
		return EnemyPurse
	EndIf
	If !kGroup || aiIndex >= kGroup.Length
		return None
	EndIf
	return kGroup[aiIndex]
EndFunction

Function EATNotify(int aiCode)
	int n1 = EnderalAllTogether.GetSharedValue("tg:n1", 0)
	int n2 = EnderalAllTogether.GetSharedValue("tg:n2", 0)
	String sOpp = "The opponent"
	ObjectReference kOpp = Game.GetFormEx(EnderalAllTogether.GetSharedValue("tg:opp", 0)) as ObjectReference
	If kOpp
		sOpp = kOpp.GetDisplayName()
	EndIf
	String s
	If aiCode == 1
		s = "Your partner bets " + n1 + " gold, " + sOpp + " " + n2 + "."
	ElseIf aiCode == 2
		s = "Your partner's cards: " + n1 + "."
	ElseIf aiCode == 3
		s = "Your partner throws the dice: " + n1 + ", total " + n2 + "."
	ElseIf aiCode == 4
		s = sOpp + " caught your partner cheating! The pot drops by " + n1 + " gold."
	ElseIf aiCode == 5
		s = "Your partner swapped a card unnoticed."
	ElseIf aiCode == 6
		s = sOpp + "'s cards: " + n1 + "."
	ElseIf aiCode == 7
		s = sOpp + " throws the dice: " + n1 + ", total " + n2 + "."
	ElseIf aiCode == 8 || aiCode == 27
		s = "Your partner wins " + n1 + " gold!"
	ElseIf aiCode == 9 || aiCode == 28
		s = "Your partner loses " + n1 + " gold."
	ElseIf aiCode == 10 || aiCode == 29
		s = "A draw: nobody wins."
	ElseIf aiCode == 21
		s = "Your partner bets " + n1 + " gold."
	ElseIf aiCode == 22
		s = "The target score is " + n1 + "."
	ElseIf aiCode == 23
		s = "Heads: your partner throws first."
	ElseIf aiCode == 24
		s = "Tails: " + sOpp + " throws first."
	ElseIf aiCode == 25
		s = "Your partner throws " + n1 + ", score " + n2 + "."
	ElseIf aiCode == 26
		s = sOpp + " throws " + n1 + ", score " + n2 + "."
	EndIf
	If s
		Debug.Notification(s)
	EndIf
EndFunction

; ---- both ----

; Disables (abHide) this game's copy of every other player in your cell, or brings back the ones it disabled.
Function EATHideOthers(bool abHide)
	If !kEATHidden
		kEATHidden = new Actor[8]
	EndIf
	If abHide
		Cell kCell = PlayerRef.GetParentCell()
		int n = 0
		If kCell
			n = kCell.GetNumRefs(62) ; characters
		EndIf
		While n > 0
			n -= 1
			Actor kActor = kCell.GetNthRef(n, 62) as Actor
			If kActor && kActor != PlayerRef && kActor.IsEnabled() && EnderalAllTogether.IsPartner(kActor)
				int i = kEATHidden.Find(kActor)
				If i < 0
					i = kEATHidden.Find(None)
				EndIf
				If i >= 0
					kEATHidden[i] = kActor
					kActor.Disable()
				EndIf
			EndIf
		EndWhile
	Else
		int i = kEATHidden.Length
		While i > 0
			i -= 1
			If kEATHidden[i]
				kEATHidden[i].Enable()
				kEATHidden[i] = None
			EndIf
		EndWhile
	EndIf
EndFunction

Function EATKeepUpdating()
	If !bEATUpdating
		bEATUpdating = true
		RegisterForSingleUpdate(1.0)
	EndIf
EndFunction

Event OnUpdate()
	bEATUpdating = false
	If bEATHosting
		EATHideOthers(true)
	EndIf
	If bEATWatching
		If !EATPartnerPlaying() ; their game is gone (crash, left the party): don't stay stuck in the seat
			EATStopWatching()
		Else
			EATHideOthers(true)
		EndIf
	EndIf
	If bEATHosting || bEATWatching
		EATKeepUpdating()
	EndIf
EndEvent
