load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "law",
    src = "8_cfr_214.1_l_2.mp3",
    visibility = ["//visibility:public"],
)

music_track(
    name = "play",
    src = "timeout_60.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    timeout = "short",
    srcs = ["timeout_60_test.cc"],
    deps = ["@googletest//:gtest_main"],
)
