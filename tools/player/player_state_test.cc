#include "player_state.h"

#include <gtest/gtest.h>

namespace player {
namespace {

template <typename T> bool has(const std::vector<Effect> &effects) {
  for (const auto &e : effects) {
    if (std::holds_alternative<T>(e))
      return true;
  }
  return false;
}

template <typename T> T get(const std::vector<Effect> &effects) {
  for (const auto &e : effects) {
    if (const auto *p = std::get_if<T>(&e))
      return *p;
  }
  ADD_FAILURE() << "Expected effect not found";
  return T{};
}

class PlayerStateTest : public ::testing::Test {
protected:
  // 3 tracks: 10s, 20s, 15s. Seek delta 2s.
  PlayerState state{{10.0f, 20.0f, 15.0f}, 2.0f};

  void SetPosition(float pos) {
    state.start();
    state.tick(pos, false, true);
  }

  void SetTrackAndPosition(int track, float pos) {
    state.start();
    for (int i = 0; i < track; ++i) {
      state.process({Action::SkipForward});
    }
    state.tick(pos, false, true);
  }
};

// --- Seeking ---

TEST_F(PlayerStateTest, SeekForwardWithinTrack) {
  SetPosition(5.0f);
  auto effects = state.process({Action::SeekForward});
  EXPECT_FLOAT_EQ(state.position(), 7.0f);
  EXPECT_TRUE(has<SeekTo>(effects));
  EXPECT_FLOAT_EQ(get<SeekTo>(effects).seconds, 7.0f);
}

TEST_F(PlayerStateTest, SeekBackwardWithinTrack) {
  SetPosition(5.0f);
  auto effects = state.process({Action::SeekBackward});
  EXPECT_FLOAT_EQ(state.position(), 3.0f);
  EXPECT_TRUE(has<SeekTo>(effects));
  EXPECT_FLOAT_EQ(get<SeekTo>(effects).seconds, 3.0f);
}

TEST_F(PlayerStateTest, AccumulatedSeekSteps) {
  SetPosition(0.0f);
  auto effects = state.process({Action::SeekForward, Action::SeekForward,
                                Action::SeekForward, Action::SeekBackward});
  // 3 forward - 1 backward = net 2 steps * 2.0 = +4.0
  EXPECT_FLOAT_EQ(state.position(), 4.0f);
  EXPECT_TRUE(has<SeekTo>(effects));
}

TEST_F(PlayerStateTest, NetZeroSeeksCancelOut) {
  SetPosition(5.0f);
  auto effects = state.process({Action::SeekForward, Action::SeekBackward});
  EXPECT_TRUE(effects.empty());
  EXPECT_FLOAT_EQ(state.position(), 5.0f);
}

TEST_F(PlayerStateTest, SeekForwardCrossTrack) {
  SetPosition(9.0f);
  auto effects = state.process({Action::SeekForward});
  // 9 + 2 = 11 → track 1 at 1.0
  EXPECT_EQ(state.current_track(), 1);
  EXPECT_FLOAT_EQ(state.position(), 1.0f);
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 1);
  EXPECT_FLOAT_EQ(get<LoadTrack>(effects).seek_to_seconds, 1.0f);
}

TEST_F(PlayerStateTest, SeekBackwardCrossTrack) {
  SetTrackAndPosition(1, 1.0f);
  auto effects = state.process({Action::SeekBackward});
  // 1 - 2 = -1 → track 0 at 9.0
  EXPECT_EQ(state.current_track(), 0);
  EXPECT_FLOAT_EQ(state.position(), 9.0f);
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 0);
  EXPECT_FLOAT_EQ(get<LoadTrack>(effects).seek_to_seconds, 9.0f);
}

TEST_F(PlayerStateTest, MultiTrackCascade) {
  SetPosition(0.0f);
  std::vector<Action> actions(15, Action::SeekForward);
  auto effects = state.process(actions);
  // 15 * 2.0 = 30.0 → 30-10=20 (track1) → 20-20=0 (track2)
  EXPECT_EQ(state.current_track(), 2);
  EXPECT_FLOAT_EQ(state.position(), 0.0f);
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 2);
}

TEST_F(PlayerStateTest, SeekBackwardClampsAtTrackZero) {
  SetPosition(1.0f);
  auto effects = state.process({Action::SeekBackward});
  // 1 - 2 = -1 → clamp to 0 at track 0
  EXPECT_EQ(state.current_track(), 0);
  EXPECT_FLOAT_EQ(state.position(), 0.0f);
  EXPECT_TRUE(has<SeekTo>(effects));
  EXPECT_FLOAT_EQ(get<SeekTo>(effects).seconds, 0.0f);
}

TEST_F(PlayerStateTest, SeekPastLastTrackFinishes) {
  SetTrackAndPosition(2, 14.0f);
  auto effects = state.process({Action::SeekForward});
  // 14 + 2 = 16 > 15 → past last track
  EXPECT_TRUE(state.finished());
  EXPECT_TRUE(has<Finished>(effects));
}

// --- Race condition (the critical fix) ---

TEST_F(PlayerStateTest, RapidSeekUsesPositionNotAudioCursor) {
  SetPosition(3.0f);
  // First seek: 3 + 2 = 5
  state.process({Action::SeekForward});
  EXPECT_FLOAT_EQ(state.position(), 5.0f);

  // Audio still reports stale 3
  state.tick(3.0f, false, false);
  EXPECT_FLOAT_EQ(state.position(), 5.0f);

  // Second seek uses position_ (5), not audio cursor (3)
  auto effects = state.process({Action::SeekForward});
  EXPECT_FLOAT_EQ(state.position(), 7.0f);
  EXPECT_TRUE(has<SeekTo>(effects));
}

TEST_F(PlayerStateTest, RapidSeekAcrossBoundaryWhileStale) {
  SetPosition(9.0f);
  // Seek crosses to track 1 at 1.0
  state.process({Action::SeekForward});
  EXPECT_EQ(state.current_track(), 1);
  EXPECT_FLOAT_EQ(state.position(), 1.0f);

  // Audio stale (track changed, cursor meaningless)
  state.tick(0.0f, false, false);

  // Next seek from position_ (1.0 on track 1): 1 + 2 = 3
  auto effects = state.process({Action::SeekForward});
  EXPECT_EQ(state.current_track(), 1);
  EXPECT_FLOAT_EQ(state.position(), 3.0f);
}

TEST_F(PlayerStateTest, MultipleSeeksWhilePausedAccumulate) {
  SetPosition(3.0f);
  state.process({Action::TogglePause}); // pause

  state.process({Action::SeekForward}); // 3 + 2 = 5
  EXPECT_FLOAT_EQ(state.position(), 5.0f);

  // Audio still at 3 (paused, stale)
  state.tick(3.0f, false, false);

  state.process({Action::SeekForward}); // 5 + 2 = 7
  EXPECT_FLOAT_EQ(state.position(), 7.0f);
}

// --- Pause interaction ---

TEST_F(PlayerStateTest, TogglePause) {
  SetPosition(0.0f);
  EXPECT_FALSE(state.paused());

  auto effects = state.process({Action::TogglePause});
  EXPECT_TRUE(state.paused());
  EXPECT_TRUE(has<Stop>(effects));
  EXPECT_FALSE(has<Start>(effects));

  effects = state.process({Action::TogglePause});
  EXPECT_FALSE(state.paused());
  EXPECT_TRUE(has<Start>(effects));
  EXPECT_FALSE(has<Stop>(effects));
}

TEST_F(PlayerStateTest, DoublePauseCancels) {
  SetPosition(0.0f);
  bool was_paused = state.paused();
  auto effects = state.process({Action::TogglePause, Action::TogglePause});
  EXPECT_EQ(state.paused(), was_paused);
  EXPECT_TRUE(effects.empty());
}

TEST_F(PlayerStateTest, SeekWhilePausedNoStart) {
  SetPosition(5.0f);
  state.process({Action::TogglePause}); // pause

  auto effects = state.process({Action::SeekForward});
  EXPECT_TRUE(state.paused());
  EXPECT_TRUE(has<Stop>(effects));
  EXPECT_TRUE(has<SeekTo>(effects));
  EXPECT_FALSE(has<Start>(effects));
}

TEST_F(PlayerStateTest, SkipWhilePausedStaysPaused) {
  SetPosition(0.0f);
  state.process({Action::TogglePause}); // pause

  auto effects = state.process({Action::SkipForward});
  EXPECT_TRUE(state.paused());
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_FALSE(has<Start>(effects));
}

// --- Track skipping ---

TEST_F(PlayerStateTest, SkipForward) {
  SetPosition(5.0f);
  auto effects = state.process({Action::SkipForward});
  EXPECT_EQ(state.current_track(), 1);
  EXPECT_FLOAT_EQ(state.position(), 0.0f);
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_TRUE(has<Start>(effects));
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 1);
}

TEST_F(PlayerStateTest, SkipBackwardAtZero) {
  SetPosition(5.0f);
  auto effects = state.process({Action::SkipBackward});
  EXPECT_EQ(state.current_track(), 0);
  EXPECT_FLOAT_EQ(state.position(), 0.0f);
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 0);
}

TEST_F(PlayerStateTest, SkipPastLastTrackFinishes) {
  SetTrackAndPosition(2, 5.0f);
  auto effects = state.process({Action::SkipForward});
  EXPECT_TRUE(state.finished());
  EXPECT_TRUE(has<Finished>(effects));
}

// --- Track lifecycle ---

TEST_F(PlayerStateTest, NaturalTrackEnd) {
  SetPosition(9.9f);
  auto effects = state.tick(10.0f, true, true);
  EXPECT_EQ(state.current_track(), 1);
  EXPECT_TRUE(has<LoadTrack>(effects));
  EXPECT_TRUE(has<Start>(effects));
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 1);
}

TEST_F(PlayerStateTest, NaturalEndOfLastTrack) {
  SetTrackAndPosition(2, 14.9f);
  auto effects = state.tick(15.0f, true, true);
  EXPECT_TRUE(state.finished());
  EXPECT_TRUE(has<Finished>(effects));
}

TEST_F(PlayerStateTest, QuitOverridesEverything) {
  SetPosition(5.0f);
  auto effects =
      state.process({Action::SeekForward, Action::SkipForward, Action::Quit});
  EXPECT_TRUE(state.finished());
  EXPECT_TRUE(has<Finished>(effects));
  EXPECT_FALSE(has<LoadTrack>(effects));
  EXPECT_FALSE(has<SeekTo>(effects));
}

// Quitting is not the same as finishing the album: only Action::Quit sets
// quit(), so reaching the end by playing, skipping, or seeking exits cleanly.
TEST_F(PlayerStateTest, QuitSetsQuitFlag) {
  SetPosition(5.0f);
  state.process({Action::Quit});
  EXPECT_TRUE(state.finished());
  EXPECT_TRUE(state.quit());
}

TEST_F(PlayerStateTest, FinishingWithoutQuitLeavesQuitUnset) {
  SetTrackAndPosition(2, 14.9f);
  state.tick(15.0f, true, true);
  EXPECT_TRUE(state.finished());
  EXPECT_FALSE(state.quit());
}

TEST_F(PlayerStateTest, SkipPastLastTrackLeavesQuitUnset) {
  SetTrackAndPosition(2, 5.0f);
  state.process({Action::SkipForward});
  EXPECT_TRUE(state.finished());
  EXPECT_FALSE(state.quit());
}

TEST_F(PlayerStateTest, StartFromTrackBeginsThereWithHistoryBehind) {
  PlayerState late{{10.0f, 20.0f, 15.0f}, 2.0f, 1};
  auto effects = late.start();
  EXPECT_EQ(late.current_track(), 1);
  EXPECT_EQ(get<LoadTrack>(effects).track_index, 1);
  // Earlier tracks stay reachable.
  late.process({Action::SkipBackward});
  EXPECT_EQ(late.current_track(), 0);
}

TEST_F(PlayerStateTest, StartFromOutOfRangeFallsBackToFirstTrack) {
  PlayerState oob{{10.0f, 20.0f, 15.0f}, 2.0f, 7};
  EXPECT_EQ(oob.current_track(), 0);
}

// --- Edge cases ---

TEST_F(PlayerStateTest, EmptyActionsNoEffects) {
  state.start();
  auto effects = state.process({});
  EXPECT_TRUE(effects.empty());
}

TEST_F(PlayerStateTest, ActionsAfterFinishedIgnored) {
  state.start();
  state.process({Action::Quit});
  EXPECT_TRUE(state.finished());

  auto effects = state.process({Action::SeekForward});
  EXPECT_TRUE(effects.empty());
}

} // namespace
} // namespace player
