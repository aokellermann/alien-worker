#include "gtest/gtest.h"
#include <fstream>
#include <sstream>
#include <string>

std::string file_contents(const std::string &filename) {
  std::ifstream file(filename);
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

TEST(InitialCommit, USC08) {
  const auto declaration =
      file_contents("initial_commit/declaration_of_independence.txt");
  const bool is_declared_equal =
      (declaration.find("created equal") != std::string::npos);
  ASSERT_TRUE(is_declared_equal)
      << "The initial commit does not declare all men are created equal.";

  const auto usc08 = file_contents("initial_commit/usc08.xml");
  const bool is_created_equal =
      (usc08.find("created equal") != std::string::npos);
  ASSERT_TRUE(is_created_equal) << "The initial commit is commented out.";
}
