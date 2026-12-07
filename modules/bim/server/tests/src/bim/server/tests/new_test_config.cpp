// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/server/tests/new_test_config.hpp>

bim::server::config bim::server::tests::new_test_config()
{
  bim::server::config config;

  // Use port zero to get a free port from the system, thus allowing to run
  // multiple tests in parallel.
  config.port = 0;

  config.statistics_dump_delay = std::chrono::seconds(0);

  return config;
}
