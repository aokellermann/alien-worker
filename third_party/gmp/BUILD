load("@rules_foreign_cc//foreign_cc:defs.bzl", "configure_make")

configure_make(
    name = "gmp",
    configure_options = [
        "--disable-shared",
        "--disable-assembly",
    ],
    env = {"AR": ""},
    lib_source = "@gmp_src//:all",
    out_static_libs = ["libgmp.a"],
    visibility = ["//visibility:public"],
)
