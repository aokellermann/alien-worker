load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "law",
    src = "8_cfr_214.2_h_9_iv.mp3",
    visibility = ["//visibility:public"],
)

music_track(
    name = "play",
    src = "system_prune.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    srcs = ["system_prune_test.cc"],
    deps = ["@googletest//:gtest_main"],
)
