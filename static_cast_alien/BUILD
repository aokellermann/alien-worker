load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "play",
    src = "static_cast_alien.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    srcs = ["static_cast_alien_test.cc"],
    deps = ["@googletest//:gtest_main"],
)
