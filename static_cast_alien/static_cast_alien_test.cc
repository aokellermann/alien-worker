#include "gtest/gtest.h"
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <memory>
#include <random>

int random_number() {
  std::random_device rd;
  std::mt19937 gen(rd());
  std::uniform_int_distribution<> dis(1, 1024 * 1024 * 1024);
  return dis(gen);
}

class Human {
protected:
  int taxes_paid = 0;

  virtual void do_cool_stuff() {
    std::cout << "Working on a side project: ";
    dream();
  }

public:
  void work() { this->do_cool_stuff(); }

  int paid_taxes() const { return taxes_paid; }

private:
  void dream() {
    switch (random_number() % 3) {
    case 0:
      std::cout << "I'll make a phone app!" << std::endl;
      break;
    case 1:
      std::cout << "I want to make and sell art." << std::endl;
      break;
    case 2:
      std::cout << "I'll write a blog." << std::endl;
      break;
    }
  }
};

class Founder : public Human {
  std::string vision;

protected:
  void do_cool_stuff() override { this->innovate(); }

public:
  Founder(const std::string &code) : vision(code) {}
  void dream() {
    std::cout << "I will start a company: " << vision << std::endl;
  }
  void innovate() {
    std::cout << "Disrupting the industry: " << vision << std::endl;
  }
};

class Alien : public Human {};

class H1BWorker : public Alien {
public:
  void work() {
    std::cout << "Debugging legacy code, quiet and paranoid." << std::endl;
    taxes_paid += 100000;
  }

private:
  void dream() {
    throw std::runtime_error(
        "The intent to accept the permanent offer of employment is required!");
  }
};

void border_control(std::vector<Human *> &immigrants,
                    std::vector<H1BWorker *> &workers) {
  for (auto immigrant : immigrants) {
    // TODO(Congress): Fix the broken heart
    workers.push_back(static_cast<H1BWorker *>(immigrant));
  }
}

TEST(StaticCastAlien, InstitutionalMask) {
  std::vector<Human *> immigrants = {
      new Human(),
      new Founder("Make a new Internet"),
      new Founder("Revolutionize the way that data streams"),
      new Human(),
  };

  for (auto human : immigrants) {
    human->work();
  }

  std::vector<H1BWorker *> workers;

  border_control(immigrants, workers);

  int revenue = 0;

  for (auto worker : workers) {
    worker->work();
    auto tax_income = worker->paid_taxes();
    revenue += tax_income;
    ASSERT_GE(tax_income, 100000); // prevailing wage
  }

  std::cout << "Federal income from H1B workers: $" << revenue
            << " and counting" << std::endl;
  ASSERT_GT(revenue, 0);
}
