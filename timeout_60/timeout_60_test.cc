#include "gtest/gtest.h"
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

void apply_for_jobs() {
  std::cout << "[ENGINEER] Updating resume and applying to jobs" << std::endl;
  std::this_thread::sleep_for(std::chrono::seconds(10));
}

void wait_for_interviews() {
  std::cout << "[ENGINEER] Waiting for interviews" << std::endl;
  std::this_thread::sleep_for(std::chrono::seconds(10));
}

void interview() {
  std::cout << "[ENGINEER] Interviewing" << std::endl;
  std::this_thread::sleep_for(std::chrono::seconds(25));
}

void wait_for_budget_approval() {
  std::cout << "[EMPLOYER] Budget unapproved, checking with legal" << std::endl;
  std::this_thread::sleep_for(std::chrono::seconds(13));
}

std::string find_job() {
  apply_for_jobs();
  wait_for_interviews();
  interview();
  wait_for_budget_approval();
  const std::string position = "Senior Staff Engineer";
  std::cout << "[ENGINEER] Got an offer for " << position << std::endl;
  return position;
}

bool premium_processing(const std::string &role) {
  std::cout << "[LAWYER] Filing I-129 for \"" << role << "\"" << std::endl;
  std::this_thread::sleep_for(std::chrono::seconds(14));
  return true;
}

TEST(Timeout60, FindJob) {
  std::cout << "[EMPLOYER] We are restructuring the company" << std::endl;

  const std::string offer = find_job();
  const bool status_maintained = premium_processing(offer);

  std::cout << "[EMPLOYER] Welcome aboard, " << offer << std::endl;

  EXPECT_TRUE(status_maintained);
}
