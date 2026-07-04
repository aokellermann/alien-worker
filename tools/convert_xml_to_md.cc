// Convert USC XML to Markdown.
//
// Usage: convert_xml_to_md <input.xml> <output.md>

#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "pugixml.hpp"

namespace {

// Strip XML namespace from a tag name.
// E.g., "{http://example.com}tag" -> "tag"
std::string strip_ns(const char *tag) {
  const char *closing_brace = std::strrchr(tag, '}');
  if (closing_brace != nullptr) {
    return std::string(closing_brace + 1);
  }
  return std::string(tag);
}

// Inline element tags whose text should be extracted recursively.
const std::unordered_set<std::string> kInlineTags = {
    "ref", "date", "i", "b", "sup", "span", "inline"};

// Structural container tags that define the document hierarchy.
const std::unordered_set<std::string> kHeadingTags = {
    "title", "chapter", "subchapter", "part", "section"};

const std::unordered_set<std::string> kListTags = {
    "subsection", "paragraph", "subparagraph", "clause", "subclause",
    "item",       "subitem",   "subsubitem",   "level"};

std::unordered_set<std::string> make_container_tags() {
  std::unordered_set<std::string> tags;
  tags.insert(kHeadingTags.begin(), kHeadingTags.end());
  tags.insert(kListTags.begin(), kListTags.end());
  tags.insert("main");
  tags.insert("uscDoc");
  return tags;
}

const std::unordered_set<std::string> kContainerTags = make_container_tags();

// Heading levels for structural elements.
const std::unordered_map<std::string, int> kHeadingLevels = {{"title", 1},
                                                             {"chapter", 2},
                                                             {"subchapter", 3},
                                                             {"part", 4},
                                                             {"section", 5}};

// Recursively retrieve all text from an element and its children.
// Handles inline elements like <ref>, <date>, <i>, <b>, <sup>, <span>, etc.
std::string get_text(pugi::xml_node node) {
  if (node.empty())
    return "";

  std::string result;

  // node.text() only gets immediate text. We need to walk children manually
  // to replicate Python's element.text + child traversal + child.tail pattern.
  //
  // In pugixml, text nodes are pcdata children. The structure mirrors
  // ElementTree's .text / .tail model via sequential pcdata and element nodes.

  for (pugi::xml_node child = node.first_child(); child;
       child = child.next_sibling()) {
    if (child.type() == pugi::node_pcdata || child.type() == pugi::node_cdata) {
      result += child.value();
    } else if (child.type() == pugi::node_element) {
      std::string tag = strip_ns(child.name());
      if (kInlineTags.count(tag) || tag == "p") {
        result += get_text(child);
      }
      // For structural children we skip their text here
      // (they'll be handled by the recursive parse).
    }
  }

  return result;
}

// Find first direct child element with given tag name (namespace-agnostic).
pugi::xml_node find_child(pugi::xml_node parent, const std::string &tag_name) {
  for (pugi::xml_node child = parent.first_child(); child;
       child = child.next_sibling()) {
    if (child.type() == pugi::node_element &&
        strip_ns(child.name()) == tag_name) {
      return child;
    }
  }
  return pugi::xml_node();
}

// Find all direct child elements with a given tag name (namespace-agnostic).
std::vector<pugi::xml_node> find_children(pugi::xml_node parent,
                                          const std::string &tag_name) {
  std::vector<pugi::xml_node> result;
  for (pugi::xml_node child = parent.first_child(); child;
       child = child.next_sibling()) {
    if (child.type() == pugi::node_element &&
        strip_ns(child.name()) == tag_name) {
      result.push_back(child);
    }
  }
  return result;
}

// Check if position i in string s is a UTF-8 encoded Unicode whitespace char.
// Returns the byte length of the whitespace char (2 or 3), or 0 if not.
int unicode_ws_len(const std::string &s, size_t i) {
  size_t remaining = s.size() - i;
  auto u = [&](size_t off) -> unsigned char { return s[i + off]; };

  // 2-byte: U+00A0 (non-breaking space) = C2 A0
  if (remaining >= 2 && u(0) == 0xC2 && u(1) == 0xA0)
    return 2;

  // 3-byte sequences starting with E2
  if (remaining >= 3 && u(0) == 0xE2) {
    // U+2000-U+200B (en/em spaces, thin space, etc.) = E2 80 80..8B
    if (u(1) == 0x80 && u(2) >= 0x80 && u(2) <= 0x8B)
      return 3;
    // U+2028 (line sep) = E2 80 A8, U+2029 (para sep) = E2 80 A9
    if (u(1) == 0x80 && (u(2) == 0xA8 || u(2) == 0xA9))
      return 3;
    // U+202F (narrow no-break space) = E2 80 AF
    if (u(1) == 0x80 && u(2) == 0xAF)
      return 3;
    // U+205F (medium math space) = E2 81 9F
    if (u(1) == 0x81 && u(2) == 0x9F)
      return 3;
  }

  // 3-byte: U+3000 (ideographic space) = E3 80 80
  if (remaining >= 3 && u(0) == 0xE3 && u(1) == 0x80 && u(2) == 0x80)
    return 3;

  // 3-byte: U+FEFF (BOM / zero-width no-break space) = EF BB BF
  if (remaining >= 3 && u(0) == 0xEF && u(1) == 0xBB && u(2) == 0xBF)
    return 3;

  return 0;
}

// Check if byte is ASCII whitespace.
bool is_ascii_ws(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// Trim whitespace (ASCII + Unicode) from both ends of a string.
// Matches Python's str.strip() behavior for Unicode whitespace.
std::string trim(const std::string &s) {
  size_t start = 0;
  while (start < s.size()) {
    if (is_ascii_ws(s[start])) {
      ++start;
    } else {
      int wl = unicode_ws_len(s, start);
      if (wl > 0) {
        start += wl;
      } else {
        break;
      }
    }
  }
  if (start >= s.size())
    return "";

  // Trim from end: scan forward tracking last non-whitespace position.
  size_t last_non_ws = start;
  size_t i = start;
  while (i < s.size()) {
    if (is_ascii_ws(s[i])) {
      ++i;
    } else {
      int wl = unicode_ws_len(s, i);
      if (wl > 0) {
        i += wl;
      } else {
        auto b = static_cast<unsigned char>(s[i]);
        int char_len = 1;
        if (b >= 0xC0 && b < 0xE0)
          char_len = 2;
        else if (b >= 0xE0 && b < 0xF0)
          char_len = 3;
        else if (b >= 0xF0)
          char_len = 4;
        i += char_len;
        last_non_ws = i;
      }
    }
  }
  return s.substr(start, last_non_ws - start);
}

// Join a vector of strings with a separator.
std::string join(const std::vector<std::string> &parts,
                 const std::string &sep) {
  std::string result;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i > 0)
      result += sep;
    result += parts[i];
  }
  return result;
}

// Parse an XML element and return Markdown text.
std::string parse_element(pugi::xml_node element, int list_depth = 0) {
  std::string tag = strip_ns(element.name());
  std::string result;

  // --- Heading-level elements ---
  if (kHeadingTags.count(tag)) {
    auto it = kHeadingLevels.find(tag);
    int level = (it != kHeadingLevels.end()) ? it->second : 5;
    std::string hashes(level, '#');

    pugi::xml_node num_el = find_child(element, "num");
    pugi::xml_node heading_el = find_child(element, "heading");

    std::vector<std::string> label_parts;
    if (!num_el.empty()) {
      std::string t = trim(get_text(num_el));
      if (!t.empty())
        label_parts.push_back(t);
    }
    if (!heading_el.empty()) {
      std::string t = trim(get_text(heading_el));
      if (!t.empty())
        label_parts.push_back(t);
    }
    if (!label_parts.empty()) {
      result += hashes + " " + join(label_parts, " ") + "\n\n";
    }

    // Sections can have direct <content> with <p> children.
    pugi::xml_node content_el = find_child(element, "content");
    if (!content_el.empty()) {
      std::string txt = trim(get_text(content_el));
      if (!txt.empty()) {
        result += txt + "\n\n";
      }
    }

    // Recurse into structural children.
    for (pugi::xml_node child = element.first_child(); child;
         child = child.next_sibling()) {
      if (child.type() == pugi::node_element) {
        std::string ctag = strip_ns(child.name());
        if (kContainerTags.count(ctag)) {
          result += parse_element(child, 0);
        }
      }
    }

    // --- List-level elements (subsection, paragraph, etc.) ---
  } else if (kListTags.count(tag)) {
    std::string indent(list_depth * 2, ' ');

    pugi::xml_node num_el = find_child(element, "num");
    pugi::xml_node heading_el = find_child(element, "heading");

    std::string num_str = !num_el.empty() ? trim(get_text(num_el)) : "";
    std::string heading_str =
        !heading_el.empty() ? trim(get_text(heading_el)) : "";

    // Gather text from chapeau and content.
    std::vector<std::string> text_parts;
    pugi::xml_node chapeau_el = find_child(element, "chapeau");
    if (!chapeau_el.empty()) {
      std::string t = trim(get_text(chapeau_el));
      if (!t.empty())
        text_parts.push_back(t);
    }

    pugi::xml_node content_el = find_child(element, "content");
    if (!content_el.empty()) {
      std::string t = trim(get_text(content_el));
      if (!t.empty())
        text_parts.push_back(t);
    }

    std::string content_text = join(text_parts, " ");

    // Build the bullet line.
    std::vector<std::string> bullet_parts;
    if (!num_str.empty()) {
      bullet_parts.push_back("**" + num_str + "**");
    }
    if (!heading_str.empty()) {
      bullet_parts.push_back("*" + heading_str + "*");
    }
    if (!content_text.empty()) {
      bullet_parts.push_back(content_text);
    }

    if (!bullet_parts.empty()) {
      result += indent + "- " + join(bullet_parts, " ") + "\n";
    }

    // Continuation.
    pugi::xml_node continuation_el = find_child(element, "continuation");
    if (!continuation_el.empty()) {
      std::string cont_text = trim(get_text(continuation_el));
      if (!cont_text.empty()) {
        result += "\n" + indent + "  " + cont_text + "\n\n";
      }
    }

    // Quoted content.
    for (const auto &qc : find_children(element, "quotedContent")) {
      std::string qt = trim(get_text(qc));
      if (!qt.empty()) {
        result += "\n" + indent + "  > " + qt + "\n\n";
      }
    }

    // Recurse into structural children.
    for (pugi::xml_node child = element.first_child(); child;
         child = child.next_sibling()) {
      if (child.type() == pugi::node_element) {
        std::string ctag = strip_ns(child.name());
        if (kContainerTags.count(ctag)) {
          result += parse_element(child, list_depth + 1);
        }
      }
    }

    // --- Generic containers (main, uscDoc) ---
  } else if (tag == "main" || tag == "uscDoc") {
    for (pugi::xml_node child = element.first_child(); child;
         child = child.next_sibling()) {
      if (child.type() == pugi::node_element) {
        std::string ctag = strip_ns(child.name());
        if (kContainerTags.count(ctag)) {
          result += parse_element(child, list_depth);
        }
      }
    }
  }

  return result;
}

} // namespace

int main(int argc, char *argv[]) {
  if (argc != 3) {
    std::cerr << "Usage: " << argv[0] << " <input.xml> <output.md>"
              << std::endl;
    return 1;
  }

  const char *xml_path = argv[1];
  const char *md_path = argv[2];

  pugi::xml_document doc;
  pugi::xml_parse_result parse_result =
      doc.load_file(xml_path, pugi::parse_default | pugi::parse_ws_pcdata);
  if (!parse_result) {
    std::cerr << "XML parse error: " << parse_result.description()
              << " at offset " << parse_result.offset << std::endl;
    return 1;
  }

  pugi::xml_node root = doc.document_element();
  pugi::xml_node main_el = find_child(root, "main");

  std::string md_content;
  if (!main_el.empty()) {
    md_content = parse_element(main_el);
  } else {
    md_content = parse_element(root);
  }

  std::ofstream out(md_path);
  if (!out) {
    std::cerr << "Failed to open output file: " << md_path << std::endl;
    return 1;
  }
  out << md_content;
  out.close();

  return 0;
}
