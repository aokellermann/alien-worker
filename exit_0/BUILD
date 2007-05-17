load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "law",
    src = "20_cfr_656.30_c_2.mp3",
    visibility = ["//visibility:public"],
)

music_track(
    name = "play",
    src = "exit_0.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    timeout = "eternal",
    srcs = ["exit_0_test.cc"],
    deps = ["@googletest//:gtest_main"],
)
