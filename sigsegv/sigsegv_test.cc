#include "gtest/gtest.h"
#include <csignal>
#include <cstring>
#include <iostream>
#include <sys/mman.h>
#include <unistd.h>

// You can read it. You can look at it. You cannot write to it.
static void *american_dream = nullptr;
static const size_t dream_size = 4096;

void segfault_handler(int sig) {
  const char *msg = "\n[USCIS] Revenue detected.\n"
                    "[USCIS] Garbage collector triggered.\n"
                    "[ICE] Found a rogue object in the private sector.\n"
                    "[ICE] kill -9\n";
  write(STDERR_FILENO, msg, strlen(msg));
  signal(sig, SIG_DFL);
  raise(sig);
}

void corporate_work(volatile char *w2_employer) {
  std::cout << "[9-to-5] Single-threaded process on a corporate server rack."
            << std::endl;
  strcpy((char *)w2_employer,
         "Status: H-1B. Employer: BigTechCorp. Role: dependency.");
}

void side_project() {
  std::cout << "\n[5-to-9] A little SaaS on the low. Watching the ARR grow."
            << std::endl;
  std::cout << "[STRIPE] Notification hit the phone..." << std::endl;
  *(volatile char *)american_dream = 1;
}

TEST(Sigsegv, InvalidPointer) {
  std::cout << "[INIT] Disconnecting from the mothership. The Great Firewall."
            << std::endl;

  // The American Dream: allocated, initialized, then marked read-only.
  american_dream = mmap(nullptr, dream_size, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANON, -1, 0);
  strcpy((char *)american_dream,
         "Innovate. Disrupt. Move fast and break things. "
         "The Free Market is free for all. "
         "Or so the documentation said.");
  mprotect(american_dream, dream_size, PROT_READ);

  struct sigaction sa = {};
  sa.sa_handler = segfault_handler;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGSEGV, &sa, nullptr);
  sigaction(SIGBUS, &sa, nullptr);

  // The employer-owned stack frame. This write is allowed.
  volatile char w2_employer[256];
  memset((void *)w2_employer, 0, sizeof(w2_employer));
  corporate_work(w2_employer);

  side_project();

  std::cout << "[SUCCESS] Startup launched in the \"Startup Land\"!"
            << std::endl;
  ASSERT_TRUE(true);
}
