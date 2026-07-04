"""
This module contains a build rule for converting USC XML to Markdown.
"""

def _law_text_impl(ctx):
    src = ctx.file.src
    out = ctx.actions.declare_file(ctx.label.name + ".md")

    ctx.actions.run(
        inputs = [src],
        outputs = [out],
        executable = ctx.executable._converter,
        arguments = [src.path, out.path],
        mnemonic = "LawText",
        progress_message = "Converting %s to Markdown" % src.short_path,
    )

    return [DefaultInfo(files = depset([out]))]

law_text = rule(
    implementation = _law_text_impl,
    attrs = {
        "src": attr.label(
            allow_single_file = [".xml"],
            mandatory = True,
            doc = "The XML source file containing USC legal text.",
        ),
        "_converter": attr.label(
            default = Label("//tools:convert_xml_to_md"),
            executable = True,
            cfg = "exec",
        ),
    },
    doc = "Converts a USC XML file to a readable Markdown file.",
)
