#pragma once

#include <functional>

// State changes asked for by natives that run on a script thread (registered as fast): queued here and run on the main
// thread by the per-frame hook (main.cpp), all in the same frame. Items keep form IDs or handles, never raw pointers.
namespace EAT::Work
{
    // Any thread.
    void Push(std::function<void()> a_work);

    // Main thread, every frame in the world: runs everything queued so far. Work queued while it runs waits for the
    // next frame.
    void Drain();

    // A save about to load, a new game or the main menu (GlobalSync::OnGameUnloaded): drop what was queued for the old
    // game (its waiting scripts go with the old VM state).
    void Clear();
}
