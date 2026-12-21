// SPDX-License-Identifier: Apache-2.0
// A very small test harness, so the core tests build with only a C++ compiler.
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace shiretest {

struct Case {
  const char* name;
  void (*fn)();
  Case* next;
};

inline Case*& head() {
  static Case* h = nullptr;
  return h;
}
inline int& failures() {
  static int f = 0;
  return f;
}
inline int& checks() {
  static int c = 0;
  return c;
}

struct Register {
  Register(Case* c) {
    c->next = head();
    head() = c;
  }
};

inline int run_all() {
  int cases = 0;
  // Reverse the list so tests run in file order.
  Case* prev = nullptr;
  for (Case* c = head(); c;) {
    Case* n = c->next;
    c->next = prev;
    prev = c;
    c = n;
  }
  for (Case* c = prev; c; c = c->next) {
    const int before = failures();
    c->fn();
    ++cases;
    printf("%s %s\n", failures() == before ? "PASS" : "FAIL", c->name);
  }
  printf("\n%d cases, %d checks, %d failures\n", cases, checks(), failures());
  return failures() ? 1 : 0;
}

}  // namespace shiretest

#define SHIRE_TEST(name)                                                   \
  static void name();                                                      \
  static shiretest::Case name##_case = {#name, &name, nullptr};            \
  static shiretest::Register name##_reg(&name##_case);                     \
  static void name()

#define CHECK(cond)                                                                     \
  do {                                                                                  \
    ++shiretest::checks();                                                              \
    if (!(cond)) {                                                                      \
      ++shiretest::failures();                                                          \
      printf("  %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);                \
    }                                                                                   \
  } while (0)

#define CHECK_NEAR(a, b, tol)                                                           \
  do {                                                                                  \
    ++shiretest::checks();                                                              \
    const double va_ = (a), vb_ = (b);                                                  \
    if (!(fabs(va_ - vb_) <= (tol))) {                                                  \
      ++shiretest::failures();                                                          \
      printf("  %s:%d: %s = %.4f, expected %.4f +/- %.4f\n", __FILE__, __LINE__, #a, va_, \
             vb_, (double)(tol));                                                       \
    }                                                                                   \
  } while (0)

#define CHECK_STR(a, b)                                                                 \
  do {                                                                                  \
    ++shiretest::checks();                                                              \
    const char* sa_ = (a);                                                              \
    const char* sb_ = (b);                                                              \
    if (strcmp(sa_, sb_) != 0) {                                                        \
      ++shiretest::failures();                                                          \
      printf("  %s:%d: got \"%s\"\n      expected \"%s\"\n", __FILE__, __LINE__, sa_, sb_); \
    }                                                                                   \
  } while (0)

#define CHECK_CONTAINS(hay, needle)                                                     \
  do {                                                                                  \
    ++shiretest::checks();                                                              \
    if (!strstr((hay), (needle))) {                                                     \
      ++shiretest::failures();                                                          \
      printf("  %s:%d: \"%s\" does not contain \"%s\"\n", __FILE__, __LINE__, (hay), (needle)); \
    }                                                                                   \
  } while (0)
