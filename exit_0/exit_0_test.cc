#include "gtest/gtest.h"
#include <array>
#include <chrono>
#include <deque>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>

struct OKR {
  int next_status;
  int move_direction;
  int update_doc;
};

const auto kDocDefault = 0;
const auto kStatusCount = 6;
const auto kOKRs = std::array<OKR, 12>{
    OKR{1, 1, 1},  OKR{2, -1, 0}, OKR{3, -1, 1}, OKR{0, -1, 1},
    OKR{5, -1, 1}, OKR{5, 0, 0},  OKR{0, 1, 1},  OKR{4, -1, 1},
    OKR{2, -1, 1}, OKR{1, -1, 0}, OKR{4, 1, 1},  OKR{0, 1, 0},
};

bool do_task(int *cursor, int *status, std::deque<int> *doc) {
  const OKR &okr = kOKRs[(*doc)[*cursor] * kStatusCount + *status];
  if (okr.move_direction == 0) {
    return false;
  }
  if (*cursor + okr.move_direction < 0) {
    for (int k = 0; k < 8; ++k) {
      doc->push_front(kDocDefault);
      ++(*cursor);
    }
  }
  if (*cursor + okr.move_direction >= doc->size()) {
    for (int k = 0; k < 8; ++k) {
      doc->push_back(kDocDefault);
    }
  }
  (*doc)[*cursor] = okr.update_doc;
  *cursor += okr.move_direction;
  *status = okr.next_status;
  return true;
}

std::string doc_to_str(const std::deque<int> &doc) {
  std::string rich_char;
  for (std::size_t idx = 0; idx < doc.size(); idx += 8) {
    unsigned char c = 0;
    for (std::size_t k = 0; k < 8 && idx + k < doc.size(); ++k) {
      c |= static_cast<unsigned char>(doc[idx + k] & 1) << k;
    }
    if (c >= 32 && c <= 126) {
      rich_char.push_back(static_cast<char>(c));
    } else {
      unsigned cp = 0x2800u + c;
      rich_char += static_cast<char>(0xE0 | (cp >> 12));
      rich_char += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      rich_char += static_cast<char>(0x80 | (cp & 0x3F));
    }
  }
  return rich_char;
}

void work(int *cursor, int *status, std::deque<int> *doc, size_t *days) {
  std::cout << "Day " << std::setw(5) << std::setfill(' ') << *days << ": "
            << doc_to_str(*doc) << std::endl;
  for (int task_idx = 0; task_idx < 1000; ++task_idx) {
    if (!do_task(cursor, status, doc)) {
      std::cout << "Switched on day " << *days << std::endl;
      exit(0);
    }
  }
  ++(*days);
}

void wait() { std::this_thread::sleep_for(std::chrono::seconds(1)); }

void temporary_patch(int *cursor, int *status, std::deque<int> *doc) {
  size_t days = 0;
  while (true) {
    work(cursor, status, doc, &days);
    wait();
  }
}

TEST(Exit0, HaltingProblem) {
  EXPECT_EXIT(
      {
        int cursor = 32;
        int status = 0;
        std::deque<int> doc(1056, 0);
        std::string notebook = "Design Schematics and dreams.";
        for (const char c : notebook) {
          for (int i = 0; i < 8; ++i) {
            doc.push_back((c >> i) & 1);
          }
        }
        std::cout << "Looking for the line that says exit(0);" << std::endl;
        temporary_patch(&cursor, &status, &doc);
      },
      ::testing::ExitedWithCode(0), "");
}
