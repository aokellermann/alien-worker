load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "law",
    src = "8_cfr_214.2_h_1_i.mp3",
    visibility = ["//visibility:public"],
)

music_track(
    name = "play",
    src = "sigsegv.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    srcs = ["sigsegv_test.cc"],
    deps = ["@googletest//:gtest_main"],
)
