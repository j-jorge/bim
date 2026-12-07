// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/game/animation/animation_id.hpp>
#include <bim/game/component/flame_direction_fwd.hpp>

#include <array>
#include <unordered_map>

namespace bim::axmol::widget
{
  class animation_cache;
  struct animation;
}

namespace bim::game
{
  class context;
  struct animation_state;
  struct flame;
}

namespace ax
{
  class Sprite;
}

namespace bim::axmol::app
{
  class animation_bindings
  {
  public:
    animation_bindings(
        const bim::axmol::widget::animation_cache& animation_cache,
        const bim::game::context& game_context);
    ~animation_bindings();

    void apply_player(ax::Sprite& s, bool shield,
                      const bim::game::animation_state& a) const;
    void apply(ax::Sprite& s, const bim::game::animation_state& a) const;
    void apply(ax::Sprite& s, const bim::game::flame& f,
               const bim::game::animation_state& a) const;

  private:
    using animation_map =
        std::unordered_map<bim::game::animation_id,
                           const bim::axmol::widget::animation*>;

    using flame_animation_per_direction =
        std::array<animation_map, bim::game::flame_direction_count>;

    using flame_direction_per_segment =
        std::array<flame_animation_per_direction,
                   bim::game::flame_segment_count>;

  private:
    animation_map m_player_shield_animations;
    flame_direction_per_segment m_flame_animations;
    animation_map m_animations;
  };
}
