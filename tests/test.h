/* Tiny test helpers: CHECK prints the failing line, main returns the failure count. */
#ifndef CJ_TEST_H
#define CJ_TEST_H
#include <math.h>
#include <stdio.h>
static int test_failures;
#define CHECK(c) do { if (!(c)) { printf("%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); test_failures++; } } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(fabs((double)(a) - (double)(b)) <= (eps))
#define TEST_END() (printf(test_failures ? "FAILED (%d)\n" : "ok\n", test_failures), test_failures != 0)
#endif
