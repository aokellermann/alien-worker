load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "play",
    src = "ret_0x113.mp3",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    srcs = ["ret_0x113_test.cc"],
    # DARK ARTS CONFIGURATION:
    # 1. Disable stack canaries (So we can smash it)
    # 2. Keep frame pointers (So we can find where RET is stored)
    copts = [
        "-fno-stack-protector",
        "-fno-omit-frame-pointer",
        "-Wno-return-stack-address",  # Suppress warnings about what we are doing
    ],
    deps = ["@googletest//:gtest_main"],
)
