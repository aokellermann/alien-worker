load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//tools/build_defs:law_text.bzl", "law_text")
load("//tools/build_defs:music.bzl", "music_track")

music_track(
    name = "play",
    src = "initial_commit.mp3",
    visibility = ["//visibility:public"],
)

law_text(
    name = "usc08",
    src = "usc08.xml",
    visibility = ["//visibility:public"],
)

cc_test(
    name = "test",
    srcs = ["usc08_test.cc"],
    data = [
        "declaration_of_independence.txt",
        "usc08.xml",
    ],
    deps = ["@googletest//:gtest_main"],
)
