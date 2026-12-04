// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/game/context/context.hpp>

#include <bim/game/animation/animation_catalog.hpp>
#include <bim/game/context/context.hpp>
#include <bim/game/context/register_crate_animations.hpp>
#include <bim/game/context/register_flame_animations.hpp>
#include <bim/game/context/register_player_animations.hpp>
#include <bim/game/context/register_vfx_animations.hpp>

bim::game::context::context()
{
  animation_catalog& animations = create<animation_catalog>();

  register_crate_animations(*this, animations);
  register_flame_animations(*this, animations);
  register_player_animations(*this, animations);
  register_vfx_animations(*this, animations);
}
