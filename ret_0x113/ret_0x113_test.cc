#include "gtest/gtest.h"
#include <cstring>
#include <iostream>
#include <unistd.h>

// The terrible fate.
void treason_113() {
  std::cout << "\n[!] CRITICAL: EIP HIJACKED." << std::endl;
  std::cout << "[!] INTERCEPTED: Returning to Motherland..." << std::endl;
  std::cout << "[!] LOCATION: Lefortovo Prison." << std::endl;
  std::cout << "[!] STATUS: Segmentation Fault." << std::endl;

  // A segmentation fault in the heart of the nation.
  volatile int *p = nullptr;
  *p = 0;
}

// Nikolai's Journey
void f1() {
  // 1. PUSH EBP (Standard function prologue happens automatically)
  // We allocate a buffer for the knowledge to load
  volatile char life_in_america[64];

  // Initialize with hope
  strcpy((char *)life_in_america,
         "Coding inside the library under fluorescent light...");

  std::cout << "[INFO] Entered US stack frame." << std::endl;
  std::cout << "[INFO] Donate crypto to drone fund..." << std::endl;

  // 2. The FSB Exploit
  void *target_addr = (void *)&treason_113;

  // 32 pointers * 8 bytes = 256 bytes. This massive payload easily covers the
  // 64 byte buffer, compiler padding, saved registers, and the return address.
  const int exploit_words = 32;
  std::cout << "[INFO] Overflowing 'life_in_america' buffer with "
            << (exploit_words * sizeof(void *)) << " bytes of " << target_addr
            << "." << std::endl;

  // And right then, a buffer overflow happened on the sly.
  volatile void **exploit_ptr = (volatile void **)life_in_america;
  for (int i = 0; i < exploit_words; ++i) {
    exploit_ptr[i] = target_addr;
  }

  std::cout << "[INFO] Visa expired. Executing RET instruction..." << std::endl;

  // 3. RET
  // The function ends. The CPU pops the address from the stack and Jumps.
}

TEST(Ret0x113, Nikolai) {
  // Allocate Nikolai's background on the caller's stack.
  volatile char nikolai_background[512];
  memset((void *)nikolai_background, 0, sizeof(nikolai_background));
  strcpy((char *)nikolai_background,
         "Name: Nikolai. Age: 20-something. Mind: brilliant. "
         "Origin: Moscow. F-1 visa approved. "
         "Objective: process data in the States, get the knowledge to load. "
         "Non-immigrant intent required.");

  std::cout << "[START] Leaving Russia..." << std::endl;
  f1();
  std::cout << "[SUCCESS] Welcome Home!" << std::endl;
  ASSERT_TRUE(true);
}
