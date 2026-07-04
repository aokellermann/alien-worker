load("@rules_cc//cc:cc_library.bzl", "cc_library")

cc_library(
    name = "plancktimelib",
    srcs = ["planckclock.c"],
    hdrs = ["planckclock.h"],
    includes = ["."],
    visibility = ["//visibility:public"],
    deps = ["//third_party/gmp"],
)
