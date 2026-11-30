// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace bim::testing
{
  bool is_running_on_ci_with_asan();
  bool is_running_on_ci_with_tsan();
}
