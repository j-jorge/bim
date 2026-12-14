// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/animation_bindings.hpp>

#include <bim/axmol/widget/animation/animation.hpp>
#include <bim/axmol/widget/animation/animation_cache.hpp>

#include <bim/game/component/animation_state.hpp>
#include <bim/game/component/flame.hpp>
#include <bim/game/component/flame_direction.hpp>
#include <bim/game/context/context.hpp>
#include <bim/game/context/crate_animations.hpp>
#include <bim/game/context/flame_animations.hpp>
#include <bim/game/context/player_animations.hpp>
#include <bim/game/context/smoke_animations.hpp>

#include <bim/assert.hpp>
#include <bim/assume.hpp>

#include <axmol/2d/Sprite.h>

static void apply_animation(ax::Sprite& sprite,
                            const bim::axmol::widget::animation& animation,
                            const bim::game::animation_state& state)
{
  bim_assume(animation.frames.size() > 0);

  std::chrono::milliseconds t = state.elapsed_time;

  if (t.count() < 0)
    {
      sprite.setOpacity(0);
      return;
    }

  sprite.setOpacity(255);

  if (animation.total_duration.count() > 0)
    t = t % animation.total_duration;

  const bim::axmol::widget::animation::frame* frame = &animation.frames.back();

  for (std::size_t i = 1, n = animation.frames.size(); i != n; ++i)
    if (animation.frames[i].display_date > t)
      {
        frame = &animation.frames[i - 1];
        break;
      }

  sprite.setSpriteFrame(frame->sprite_frame);
  sprite.setFlippedX(frame->flip_x);
  sprite.setRotation(frame->angle);
}

bim::axmol::app::animation_bindings::animation_bindings(
    const bim::axmol::widget::animation_cache& animation_cache,
    const bim::game::context& game_context)
{
  std::string name;
  name.reserve(64);

  auto add_animation = [&](bim::game::animation_id id,
                           std::string_view n) mutable -> void
    {
      bim_assert(!m_animations.contains(id));
      m_animations[id] = &animation_cache.get(n);
    };

  {
    const bim::game::player_animations& player_animations =
        game_context.get<const bim::game::player_animations>();

    auto add_shield_animation = [&](bim::game::animation_id id,
                                    std::string_view n) mutable -> void
      {
        name = "shield_";
        name += n;
        bim_assert(!m_player_shield_animations.contains(id));
        m_player_shield_animations[id] = &animation_cache.get(name);
      };

#define add_animation_n(n) add_animation(player_animations.n, #n)
#define add_shield_animation_n(n)                                             \
  add_animation(player_animations.n, #n);                                     \
  add_shield_animation(player_animations.n, #n)

    add_shield_animation_n(idle_down);
    add_shield_animation_n(idle_left);
    add_shield_animation_n(idle_right);
    add_shield_animation_n(idle_up);

    add_shield_animation_n(walk_down);
    add_shield_animation_n(walk_left);
    add_shield_animation_n(walk_right);
    add_shield_animation_n(walk_up);

    add_animation_n(die);
    add_animation_n(burn);
#undef add_shield_animation_n
#undef add_animation_n
  }

  {
    const bim::game::flame_animations& animations =
        game_context.get<const bim::game::flame_animations>();
    const bim::game::animation_id ids[] = { animations.warm_up,
                                            animations.burn,
                                            animations.cool_down };
    constexpr std::string_view id_names[] = { "warm_up", "burn", "cool_down" };
    constexpr bim::game::flame_direction all_directions[] = {
      bim::game::flame_direction::right, bim::game::flame_direction::down,
      bim::game::flame_direction::left, bim::game::flame_direction::up
    };
    constexpr bim::game::flame_segment all_segments[] = {
      bim::game::flame_segment::tip, bim::game::flame_segment::arm,
      bim::game::flame_segment::origin
    };

    for (const bim::game::flame_segment s : all_segments)
      for (const bim::game::flame_direction d : all_directions)
        {
          for (std::size_t i = 0, n = std::size(ids); i != n; ++i)
            {
              name.clear();
              name += "flame_";
              name += bim::game::to_string(s);
              name += '_';
              name += bim::game::to_string(d);
              name += '_';
              name += id_names[i];

              bim_assert(!m_flame_animations[(int)s][(int)d].contains(ids[i]));

              m_flame_animations[(int)s][(int)d][ids[i]] =
                  &animation_cache.get(name);
            }
        }
  }

  {
    const bim::game::crate_animations& animations =
        game_context.get<const bim::game::crate_animations>();
    m_animations[animations.idle] = &animation_cache.get("crate.idle");
    m_animations[animations.burn] = &animation_cache.get("crate.burn");
  }

  {
    const bim::game::smoke_animations& animations =
        game_context.get<const bim::game::smoke_animations>();
    m_animations[animations.in_out] = &animation_cache.get("smoke.in_out");
  }
}

bim::axmol::app::animation_bindings::~animation_bindings() = default;

void bim::axmol::app::animation_bindings::apply_player(
    ax::Sprite& s, bool shield, const bim::game::animation_state& a) const
{
  if (shield)
    {
      const animation_map::const_iterator it =
          m_player_shield_animations.find(a.model);

      bim_assert(it != m_player_shield_animations.end());
      apply_animation(s, *it->second, a);
      return;
    }

  apply(s, a);
}

void bim::axmol::app::animation_bindings::apply(
    ax::Sprite& s, const bim::game::animation_state& a) const
{
  bim_assert(m_animations.contains(a.model));
  apply_animation(s, *m_animations.find(a.model)->second, a);
}

void bim::axmol::app::animation_bindings::apply(
    ax::Sprite& s, const bim::game::flame& f,
    const bim::game::animation_state& a) const
{
  const animation_map& animations =
      m_flame_animations[(int)f.segment][(int)f.direction];

  bim_assert(animations.contains(a.model));
  apply_animation(s, *animations.find(a.model)->second, a);
}
