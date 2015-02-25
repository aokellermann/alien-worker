#include "gtest/gtest.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

void system_log(const std::string &message) {
  std::cout << "[SYSTEM] " << message << std::endl;
}

class Person {
public:
  bool is_alive = true;
  const std::string name;
  std::vector<std::shared_ptr<Person>> h4_dependents;
  std::vector<std::weak_ptr<Person>> friends;

  Person(const std::string &name) : name(name) {
    system_log("Allocating " + name);
  }

  void bringChild(std::shared_ptr<Person> child) {
    this->log("Bringing child " + child->name);
    this->h4_dependents.push_back(child);
  }

  void befriend(std::shared_ptr<Person> bff) {
    this->log("Befriending " + bff->name);
    this->friends.push_back(bff);
  }

  void log(const std::string &message) {
    std::cout << "[" << name << "] " << message << std::endl;
  }

  void work() {
    if (is_alive) {
      this->log("Working");
    } else {
      throw std::runtime_error("Fatal error in the body");
    }
  }

  ~Person() {
    if (is_alive) {
      system_log("Deporting " + name);
    }
  }
};

class Employer : public Person {
public:
  Employer(const std::string &name) : Person(name) {}
  std::vector<std::shared_ptr<Person>> h1b_employees;

  void sponsor(std::shared_ptr<Person> employee) {
    this->log("Sponsoring " + employee->name);
    h1b_employees.push_back(employee);
  }

  void manage() {
    for (auto it = h1b_employees.begin(); it != h1b_employees.end(); ++it) {
      try {
        (*it)->work();
      } catch (const std::exception &e) {
        (*it)->log(e.what());
        log("Employee stopped working: voiding contract");
        h1b_employees.erase(it);
        --it;
      }
    }
  }
};

std::vector<std::shared_ptr<Person>> citizens;

TEST(SystemPrune, Root) {
  std::weak_ptr<Employer> boss;
  std::weak_ptr<Person> luis, val, ruth;
  {
    auto boss_tmp = std::make_shared<Employer>("Boss");
    auto ruth_tmp = std::make_shared<Person>("Ruth");
    citizens = {boss_tmp, ruth_tmp};
    boss = boss_tmp;
    ruth = ruth_tmp;
  }

  ASSERT_FALSE(boss.expired());
  ASSERT_FALSE(ruth.expired());

  {
    auto luis_tmp = std::make_shared<Person>("Luis");
    boss.lock()->sponsor(luis_tmp);
    auto val_tmp = std::make_shared<Person>("Val");
    luis_tmp->bringChild(val_tmp);
    ruth.lock()->befriend(val_tmp);
    luis = luis_tmp;
    val = val_tmp;
  }

  ASSERT_FALSE(luis.expired());
  ASSERT_FALSE(val.expired());

  boss.lock()->manage();
  luis.lock()->is_alive = false;
  boss.lock()->manage();

  ASSERT_TRUE(luis.expired());
  ASSERT_TRUE(val.expired());

  ruth.lock()->log("My best friend is " + ruth.lock()->friends[0].lock()->name);
}
