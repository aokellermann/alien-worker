load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "law",
    src = "ina_201_d.mp3",
    visibility = ["//visibility:public"],
)

music_track(
    name = "play",
    src = "while_not_current.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    timeout = "eternal",
    srcs = ["while_not_current_test.cc"],
    deps = ["@googletest//:gtest_main"],
)
