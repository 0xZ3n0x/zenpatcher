// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: what the watcher decides from game starts, exits and looks.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "service/launch_tracker.hpp"

using namespace patcher;

static std::optional<RunningGame> game(pid_t pid, const char* elf = "eboot.bin")
{
    return RunningGame{pid, 0x400000, 0x1000, "CUSA00001", elf, ""};
}

static ApplyResult result(int applied, bool complete)
{
    ApplyResult r;
    r.applied = applied;
    r.complete = complete;
    return r;
}

TEST(LaunchTracker, GameStarts)
{
    LaunchTracker w;
    // The system does not report the game yet: look again, a limited number
    // of times.
    w.onGameExec(100);
    int looks = 0;
    while (w.onLook(std::nullopt, false, 5000).lookAgainMs == kLookMs)
    {
        looks++;
    }
    EXPECT_EQ(looks, kLooks);

    w.onGameExec(100);
    LaunchTracker::Look look = w.onLook(game(100), false, 5000);
    EXPECT_TRUE(look.waitMs == 5000 && look.lookAgainMs == 0);
    EXPECT_TRUE(w.isPending(100));
    // Found again by a later look, it is not new.
    EXPECT_TRUE(w.onLook(game(100), false, 5000).waitMs < 0);

    LaunchTracker::Retry retry = w.onPatched(result(1, true));
    EXPECT_TRUE(retry.afterMs == 0 && !retry.gaveUp);
    EXPECT_TRUE(!w.isPending(100) && w.lastPatched() == 100);
    EXPECT_TRUE(w.onLook(game(100), false, 5000).waitMs < 0); // patched: not again
}

TEST(LaunchTracker, Retries)
{
    LaunchTracker w;
    w.onGameExec(100);
    w.onLook(game(100), false, 0);
    int waits[kAttempts] = {};
    int n = 0;
    LaunchTracker::Retry retry;
    while ((retry = w.onPatched(result(0, false))).afterMs > 0)
    {
        waits[n++] = retry.afterMs;
    }
    EXPECT_EQ(n, kAttempts - 1);
    EXPECT_TRUE(waits[0] == 1500 && waits[1] == 3000 && waits[2] == 6000 && waits[3] == 8000 && waits[8] == 8000);
    EXPECT_TRUE(retry.gaveUp && w.lastPatched() == 100 && !w.isPending(100));

    // The lines written so far are kept between attempts and cleared for a
    // new game.
    LaunchTracker v;
    v.onGameExec(200);
    v.onLook(game(200), false, 0);
    v.written().insert({1, 0});
    EXPECT_TRUE(v.onPatched(result(0, false)).afterMs > 0 && v.written().size() == 1);
    v.onGameExec(200); // the process started another executable
    v.onLook(game(200, "other.elf"), false, 0);
    EXPECT_TRUE(v.written().empty() && v.isPending(200));
}

TEST(LaunchTracker, OpenAtStart)
{
    // A game open before the watcher started is tried once: it may already be
    // patched.
    LaunchTracker w;
    EXPECT_EQ(w.onLook(game(100), true, 5000).waitMs, 5000);
    LaunchTracker::Retry retry = w.onPatched(result(0, false));
    EXPECT_TRUE(retry.afterMs == 0 && retry.gaveUp);
}

TEST(LaunchTracker, ExecutableSwitch)
{
    // A collection that starts each game as a new process: the menu, then one
    // of the games.
    LaunchTracker w;
    w.onGameExec(100);
    w.onLook(game(100, "menu.elf"), false, 0);
    w.onPatched(result(1, true));
    EXPECT_EQ(w.lastPatched(), 100);

    w.onExit(100);
    EXPECT_EQ(w.lastPatched(), 0);
    w.onGameExec(101);
    EXPECT_EQ(w.onLook(game(101, "game2.elf"), false, 0).waitMs, 0);
    EXPECT_TRUE(w.isPending(101));

    // The same process starting another executable is a new game too.
    w.onPatched(result(1, true));
    w.onGameExec(101);
    EXPECT_EQ(w.onLook(game(101, "game3.elf"), false, 0).waitMs, 0);
}

TEST(LaunchTracker, Exits)
{
    LaunchTracker w;
    w.onGameExec(100);
    w.onLook(game(100), false, 5000);
    w.onExit(999); // not ours
    EXPECT_TRUE(w.isPending(100));
    w.onExit(100);
    EXPECT_TRUE(!w.isPending(100) && w.lastPatched() == 0);

    // The sandbox fallback sees no exits: a look that finds no game forgets
    // the last one.
    w.onSandboxChange();
    w.onLook(game(200), false, 0);
    w.onPatched(result(1, true));
    EXPECT_EQ(w.lastPatched(), 200);
    w.onSandboxChange();
    w.onLook(std::nullopt, false, 0);
    EXPECT_EQ(w.lastPatched(), 0);
}

TEST(LaunchTracker, DropPending)
{
    LaunchTracker w;
    w.onGameExec(100);
    w.onLook(game(100), false, 0);
    w.dropPending();
    EXPECT_FALSE(w.isPending(100));
    EXPECT_FALSE(w.isPending(0));
}
