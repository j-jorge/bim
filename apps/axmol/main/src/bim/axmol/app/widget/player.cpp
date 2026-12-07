// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/widget/player.hpp>

#include <bim/axmol/app/animation_bindings.hpp>

#include <bim/axmol/widget/add_group_as_children.hpp>
#include <bim/axmol/widget/apply_bounds.hpp>
#include <bim/axmol/widget/factory/sprite.hpp>
#include <bim/axmol/widget/implement_widget.hpp>
#include <bim/axmol/widget/shader_catalog.hpp>

#include <bim/game/constant/max_player_count.hpp>

#include <bim/assume.hpp>

#include <axmol/2d/Sprite.h>

#define x_widget_scope bim::axmol::app::player::
#define x_widget_type_name controls
#define x_widget_controls x_widget(ax::Sprite, body)
#include <bim/axmol/widget/implement_controls_struct.hpp>

bim_implement_widget(bim::axmol::app::player);

#include <axmol/renderer/backend/ProgramState.h>

bim::axmol::app::player::player(const bim::axmol::widget::context& context,
                                const iscool::style::declaration& style)
  : m_context(context)
  , m_controls(context, style.get_declaration_or_empty("widgets"))
  , m_style_bounds(*style.get_declaration("bounds"))
  , m_program_state(
        new ax::backend::ProgramState(context.shaders.find("player")))
  , m_blue_cyan_uniform(
        m_program_state->getUniformLocation("blue_cyan_rotation"))
{
  m_program_state->autorelease();
  m_program_state->updateBatchId();

  // Ownership transfered to the sprite.
  m_controls->body->setProgramState(m_program_state);

  setCascadeOpacityEnabled(true);
}

bim::axmol::app::player::~player() = default;

void bim::axmol::app::player::configure(std::uint8_t player_index)
{
  bim_assume(player_index < bim::game::g_max_player_count);

  static constexpr ax::Vec2
      blue_cyan_rotation[bim::game::g_max_player_count] = {
        { 0.0f, 0.0f },
        { -110.0f, -80.0f },
        { 80.0f, 90.0f },
        { 135.0f, 160.0f },
      };

  const ax::Vec2& rotation = blue_cyan_rotation[player_index];
  m_program_state->setUniform(m_blue_cyan_uniform, &rotation,
                              sizeof(rotation));
}

void bim::axmol::app::player::set_animation(
    const animation_bindings& animations, bool shield,
    const bim::game::animation_state& state)
{
  animations.apply_player(*m_controls->body, shield, state);
}

void bim::axmol::app::player::setContentSize(const ax::Size& size)
{
  if (size.equals(getContentSize()))
    return;

  ax::Node::setContentSize(size);
  bim::axmol::widget::apply_bounds(m_context, m_controls->all_nodes,
                                   m_style_bounds);
}

bool bim::axmol::app::player::init()
{
  if (!ax::Node::init())
    return false;

  bim::axmol::widget::add_group_as_children(*this, m_controls->all_nodes);

  // We need a default size to be properly scaled in the arena.
  setContentSize(m_controls->body->getContentSize());

  return true;
}
