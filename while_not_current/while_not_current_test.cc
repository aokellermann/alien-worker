#include "gtest/gtest.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <thread>
#include <vector>

std::mt19937 gen(1990);

const float days_per_second = 6.0f;
const int quota_per_year = lround(140000 * 0.07);

std::chrono::year_month_day date =
    std::chrono::year{2026} / std::chrono::month{7} / std::chrono::day{1};
std::optional<std::chrono::year_month_day> date_for_filing = std::nullopt;
std::optional<std::chrono::year_month_day> final_action_date = std::nullopt;

std::chrono::year quota_year = std::chrono::year{2026};
int remaining_quota_this_year = 0;

struct Case {
  Case(const std::chrono::year_month_day priority_date, int dependent_count)
      : dependent_count(dependent_count), priority_date(priority_date) {}

  static std::chrono::days get_processing_time() {
    static std::uniform_int_distribution<> dis(30, 730);
    const auto days_diff = dis(gen);
    return std::chrono::days(days_diff);
  }

  int dependent_count;

  std::chrono::days processing_time = Case::get_processing_time();

  std::chrono::year_month_day priority_date;
  std::optional<std::chrono::year_month_day> i485_filed_date = std::nullopt;
  std::optional<std::chrono::year_month_day> i485_approved_date = std::nullopt;
};

std::vector<std::shared_ptr<Case>> all_cases;

void log(const std::string &message) {
  std::cout << "[" << std::chrono::year_month_day(date) << "] " << message
            << std::endl;
}

bool current(const std::shared_ptr<Case> &c) {
  return final_action_date >= c->priority_date;
}

int file_cases() {
  int filed_count = 0;
  for (auto &c : all_cases) {
    if (!c->i485_filed_date.has_value() &&
        c->priority_date <= date_for_filing) {
      c->i485_filed_date = std::chrono::year_month_day(date);
      ++filed_count;
    }
  }
  return filed_count;
}

int process_cases() {
  if (!final_action_date.has_value()) {
    return 0;
  }

  int approved_count = 0;
  for (auto &c : all_cases) {
    if (remaining_quota_this_year <= 0) {
      break;
    }

    if (c->i485_filed_date.has_value() && !c->i485_approved_date.has_value() &&
        c->priority_date <= final_action_date.value() &&
        std::chrono::sys_days(date) >=
            std::chrono::sys_days(c->i485_filed_date.value()) +
                c->processing_time) {
      c->i485_approved_date = std::chrono::year_month_day(date);
      // Wang v. Blinken, 3 F.4th 479 (D.C. Cir. 2021)
      remaining_quota_this_year -= (1 + c->dependent_count);
      ++approved_count;
    }
  }
  return approved_count;
}

std::chrono::year_month_day quota_end_date() {
  return quota_year / std::chrono::month{10} / std::chrono::day{1};
}

bool crossed_year_boundary(const std::chrono::year_month_day &date) {
  return date >= quota_end_date();
}

void publish_visa_bulletin() {
  if (crossed_year_boundary(date)) {
    if (remaining_quota_this_year > 0) {
      log(std::format("WARNING: {} visas left unused from the previous year",
                      remaining_quota_this_year));
    }
    quota_year = date.year() + std::chrono::years{1};
    remaining_quota_this_year = quota_per_year;
    int family_spillover = gen() % quota_per_year;
    remaining_quota_this_year += family_spillover;
  }

  if (remaining_quota_this_year <= 0) {
    final_action_date = std::nullopt;
    date_for_filing = std::nullopt;
    log("Final action date is now UNAVAILABLE");
    return;
  }

  const auto days_until_year_end =
      (std::chrono::sys_days(quota_end_date()) - std::chrono::sys_days(date))
          .count();
  const float fraction_for_next_month = 1.0f / (days_until_year_end / 30.0f);
  const int quota_for_next_month =
      lround(remaining_quota_this_year * fraction_for_next_month);

  for (int case_idx = 0, case_count = 0; case_count < remaining_quota_this_year;
       ++case_idx) {
    if (all_cases.size() <= case_idx) {
      break;
    }
    const auto &c = all_cases[case_idx];
    if (!c->i485_approved_date.has_value()) {
      ++case_count;
    }
    if (case_count <= quota_for_next_month) {
      final_action_date = all_cases[case_idx]->priority_date;
    }
    date_for_filing = all_cases[case_idx]->priority_date;
  }

  if (final_action_date.has_value() && (gen() % 128) == 0) {
    std::uniform_int_distribution<> dis(1, 365);
    const auto days_diff = dis(gen);
    final_action_date = std::chrono::year_month_day(
        std::chrono::sys_days(final_action_date.value()) +
        std::chrono::days(days_diff));
  }

  if (final_action_date.has_value() && date_for_filing.has_value() &&
      final_action_date.value() > date_for_filing.value()) {
    date_for_filing = final_action_date;
  }

  log(std::format("Final action date is now {}", final_action_date.value()));
}

std::chrono::days advance_date() {
  const auto previous = std::chrono::sys_days(date);
  date += std::chrono::months{1};
  publish_visa_bulletin();
  file_cases();
  process_cases();
  return std::chrono::sys_days(date) - previous;
}

void wait() {
  const auto days_diff = advance_date();
  std::this_thread::sleep_for(
      std::chrono::duration<float>(days_diff.count() / days_per_second));
}

TEST(WhileNotCurrent, Wait) {
  for (int i = 0; i < 1200000; ++i) {
    std::uniform_int_distribution<> dis(0, 7558);
    const auto random_days = dis(gen);
    const auto random_priority_date = std::chrono::year_month_day(
        std::chrono::sys_days(std::chrono::year{2013} / std::chrono::month{9} /
                              std::chrono::day{1}) +
        std::chrono::days(random_days));

    std::uniform_int_distribution<> dependent_dis(0, 3);
    const auto random_dependent_count = dependent_dis(gen);
    all_cases.emplace_back(
        std::make_shared<Case>(random_priority_date, random_dependent_count));
  }
  auto my_case = std::make_shared<Case>(
      std::chrono::year{2026} / std::chrono::month{7} / std::chrono::day{6}, 1);
  all_cases.push_back(my_case);
  std::sort(all_cases.begin(), all_cases.end(),
            [](const std::shared_ptr<Case> &a, const std::shared_ptr<Case> &b) {
              return a->priority_date < b->priority_date;
            });

  log("Case Status: approved");
  log(std::format("Priority Date: {}", my_case->priority_date));

  while (!current(my_case)) {
    wait();
  }

  log("Congratulations, sir, your date is now current!");

  while (!my_case->i485_approved_date.has_value()) {
    wait();
  }

  log("Finally legal");
}
