// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/app/main_timer_display_string.hpp>

#include <bim/game/component/game_timer.hpp>
#include <bim/game/component/timer.hpp>

#include <entt/entity/registry.hpp>

#include <fmt/format.h>

std::string bim::app::main_timer_display_string(const entt::registry& registry)
{
  for (const auto&& [_, timer] :
       registry.view<bim::game::timer, bim::game::game_timer>().each())
    {
      const int duration_in_second =
          std::chrono::duration_cast<std::chrono::seconds>(timer.duration)
              .count();

      const int seconds = duration_in_second % 60;
      const int minutes = duration_in_second / 60;

      return fmt::format("{:02}:{:02}", minutes, seconds);
    }

  return {};
}
