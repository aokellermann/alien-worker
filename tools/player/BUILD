load("@rules_cc//cc:cc_binary.bzl", "cc_binary")
load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("@rules_cc//cc:objc_library.bzl", "objc_library")

package(default_visibility = ["//visibility:public"])

cc_library(
    name = "player_state",
    srcs = ["player_state.cc"],
    hdrs = ["player_state.h"],
    includes = ["."],
)

cc_library(
    name = "display",
    srcs = ["display.cc"],
    hdrs = ["display.h"],
    includes = ["."],
    deps = ["//third_party/plancktimelib"],
)

cc_library(
    name = "input",
    srcs = ["input.cc"],
    hdrs = ["input.h"],
    includes = ["."],
    deps = [":player_state"],
)

cc_library(
    name = "lyrics",
    srcs = ["lyrics.cc"],
    hdrs = ["lyrics.h"],
    includes = ["."],
)

# macOS media-remote bridge (AirPods, media keys, Control Center). The .mm
# needs the Objective-C++ toolchain, so non-macOS platforms get a stub.
objc_library(
    name = "media_remote_macos",
    srcs = ["media_remote_macos.mm"],
    hdrs = ["media_remote.h"],
    copts = [
        "-fobjc-arc",
        "-std=c++20",
    ],
    includes = ["."],
    linkopts = [
        "-framework CoreFoundation",
        "-framework Foundation",
        "-framework MediaPlayer",
    ],
    target_compatible_with = ["@platforms//os:macos"],
    deps = [":player_state"],
)

cc_library(
    name = "media_remote_stub",
    srcs = ["media_remote_stub.cc"],
    hdrs = ["media_remote.h"],
    includes = ["."],
    deps = [":player_state"],
)

cc_library(
    name = "metadata",
    srcs = ["metadata.cc"],
    hdrs = ["metadata.h"],
    includes = ["."],
    deps = [":lyrics"],
)

cc_binary(
    name = "player",
    srcs = ["player.cc"],
    deps = [
        ":display",
        ":input",
        ":lyrics",
        ":metadata",
        ":player_state",
        "//third_party/miniaudio",
    ] + select({
        "@platforms//os:macos": [":media_remote_macos"],
        "//conditions:default": [":media_remote_stub"],
    }),
)

cc_test(
    name = "player_state_test",
    srcs = ["player_state_test.cc"],
    deps = [
        ":player_state",
        "@googletest//:gtest_main",
    ],
)

cc_test(
    name = "lyrics_test",
    srcs = ["lyrics_test.cc"],
    deps = [
        ":lyrics",
        "@googletest//:gtest_main",
    ],
)

cc_test(
    name = "metadata_test",
    srcs = ["metadata_test.cc"],
    deps = [
        ":metadata",
        "@googletest//:gtest_main",
    ],
)
