load("@rules_cc//cc:cc_library.bzl", "cc_library")

cc_library(
    name = "miniaudio",
    hdrs = ["miniaudio.h"],
    includes = ["."],
    linkopts = select({
        "@platforms//os:linux": [
            "-lpthread",
            "-lm",
            "-ldl",
        ],
        "@platforms//os:macos": [
            "-framework CoreFoundation",
            "-framework CoreAudio",
            "-framework AudioToolbox",
        ],
        "//conditions:default": [],
    }),
    visibility = ["//visibility:public"],
)
