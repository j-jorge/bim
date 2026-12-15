// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/axmol/app/arena_display_config.hpp>
#include <bim/axmol/widget/declare_controls_struct.hpp>
#include <bim/axmol/widget/declare_widget_create_function.hpp>
#include <bim/axmol/widget/factory.hpp>

#include <bim/axmol/ref_ptr.hpp>

#include <bim/game/cell_edge_fwd.hpp>
#include <bim/game/cell_neighborhood.hpp>

#include <bim/bit_map.hpp>

#include <axmol/2d/Node.h>

#include <entt/entity/fwd.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace bim::axmol::widget
{
  class animation_cache;
  class context;
}

namespace bim::game
{
  class contest;
  struct animation_state;
  struct fractional_position_on_grid;
  struct player;
}

namespace ax
{
  class Sprite;
  class SpriteFrame;
}

namespace iscool::style
{
  class declaration;
}

namespace bim::axmol::app
{
  class animation_bindings;

  class arena final : public ax::Node
  {
  public:
    static arena* create(const bim::axmol::widget::context& widget_context,
                         const iscool::style::declaration& style,
                         const animation_bindings& animation_bindings);

    arena(const bim::axmol::widget::context& widget_context,
          const iscool::style::declaration& style,
          const animation_bindings& animation_bindings);
    ~arena();

    void setContentSize(const ax::Size& size) override;

    void prepare(std::uint8_t player_index, std::uint8_t player_count,
                 const bim::game::contest& contest);
    void refresh();

    ax::Vec2 player_to_world_space() const;

  private:
    struct fence;

  private:
    bool init() override;
    void onEnter() override;

    void update_layout();

    void create_power_up_shader(std::vector<ax::Sprite*>& sprites,
                                ax::backend::Program& p);

    void update_shader_time() const;

    template <typename T>
    void resize_to_block_width(const std::vector<T*>& nodes) const;
    template <typename T>
    void resize_to_block_width(std::span<T* const> nodes) const;

    void reset_z_order();
    void refresh_display();
    void display_static_walls();
    void display_walls();
    void display_fences(bim::game::cell_edge mask);
    void display_falling_blocks();
    template <typename Layer>
    void display_animations();
    void display_players();
    void display_player(bool local_still_alive, entt::entity e,
                        const bim::game::player& player,
                        const bim::game::fractional_position_on_grid& p,
                        const bim::game::animation_state& a);
    void display_bombs();
    void display_flames();
    template <typename T>
    void display_power_ups(const std::vector<ax::Sprite*>& assets);

    void display_fog();

    void display_at(std::size_t arena_y, ax::Node& node,
                    const ax::Vec2& position);

    ax::Vec2 grid_position_to_displayed_block_center(float x, float y) const;
    ax::Vec2 grid_position_to_display(float x, float y) const;

  private:
    const bim::axmol::widget::context& m_context;
    bim_declare_controls_struct(controls, m_controls, 3);
    const iscool::style::declaration& m_style_bounds;
    const animation_bindings* m_animation_bindings;
    const bim::game::contest* m_contest;

    std::vector<ax::Sprite*> m_players;
    std::vector<ax::backend::ProgramState*> m_player_program;
    std::array<std::vector<ax::Sprite*>,
               bim::game::cell_neighborhood_layout_count>
        m_static_walls;

    std::vector<fence> m_fences;
    bim::bit_map<bim::game::cell_edge, std::vector<ax::Sprite*>,
                 bim::game::cell_edge_count>
        m_fence_assets;

    std::vector<ax::Sprite*> m_animation_sprites;
    std::size_t m_animation_sprite_index;

    std::vector<ax::Sprite*> m_walls;
    std::vector<ax::Sprite*> m_falling_blocks;
    std::vector<ax::Sprite*> m_falling_blocks_shadows;
    std::vector<ax::Sprite*> m_bombs;
    std::vector<ax::Sprite*> m_flames;
    std::vector<ax::Sprite*> m_bomb_power_ups;
    std::vector<ax::Sprite*> m_flame_power_ups;
    std::vector<ax::Sprite*> m_invisibility_power_ups;
    std::vector<ax::Sprite*> m_shield_power_ups;

    std::vector<ax::backend::ProgramState*> m_shader_programs;
    std::vector<ax::backend::UniformLocation> m_time_uniform;

    std::vector<int> m_z_order;

    std::vector<ax::Sprite*> m_fog_sprite;
    std::array<bim::axmol::ref_ptr<ax::SpriteFrame>,
               bim::game::cell_neighborhood_layout_count>
        m_fog_frame;
    std::vector<bim::axmol::ref_ptr<ax::SpriteFrame>> m_fog_roll_in_frame;

    const float m_arena_width_in_blocks;
    arena_display_config m_display_config;

    std::uint8_t m_displayed_player;
    std::uint8_t m_local_player_index;
    bool m_layout_dirty;
  };
}

template <>
class bim::axmol::widget::factory<bim::axmol::app::arena>
{
public:
  [[nodiscard]] static bim::axmol::ref_ptr<bim::axmol::app::arena>
  create(const bim::axmol::widget::context& widget_context,
         const iscool::style::declaration& style);
};
