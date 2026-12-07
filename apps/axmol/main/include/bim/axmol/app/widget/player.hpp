// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/axmol/widget/declare_controls_struct.hpp>
#include <bim/axmol/widget/declare_widget_create_function.hpp>

#include <axmol/2d/Node.h>
#include <axmol/renderer/backend/Types.h>

#include <cstdint>

namespace bim::game
{
  struct animation_state;
}

namespace ax::backend
{
  class ProgramState;
}

namespace bim::axmol::app
{
  class animation_bindings;

  class player final : public ax::Node
  {
  public:
    bim_declare_widget_create_function(player);

    player(const bim::axmol::widget::context& context,
           const iscool::style::declaration& style);

    ~player();

    void configure(std::uint8_t player_index);

    void set_animation(const animation_bindings& animations, bool shield,
                       const bim::game::animation_state& state);

    void setContentSize(const ax::Size& size) override;

  private:
    bool init() override;

  private:
    const bim::axmol::widget::context& m_context;
    bim_declare_controls_struct(controls, m_controls, 1);

    const iscool::style::declaration& m_style_bounds;

    ax::backend::ProgramState* m_program_state;
    const ax::backend::UniformLocation m_blue_cyan_uniform;
  };
}
