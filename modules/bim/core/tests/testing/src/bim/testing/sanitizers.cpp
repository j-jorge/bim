// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/testing/sanitizers.hpp>

#include <cstdlib>

bool bim::testing::is_running_on_ci_with_asan()
{
#if __SANITIZE_ADDRESS__ || __has_feature(address_sanitizer)
  return std::getenv("CI");
#endif

  return false;
}

bool bim::testing::is_running_on_ci_with_tsan()
{
#if __SANITIZE_THREAD__ || __has_feature(thread_sanitizer)
  return std::getenv("CI");
#endif

  return false;
}
