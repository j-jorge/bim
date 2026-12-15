// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/widget/arena.hpp>

#include <bim/axmol/app/alloc_assets.hpp>
#include <bim/axmol/app/animation_bindings.hpp>

#include <bim/axmol/widget/add_group_as_children.hpp>
#include <bim/axmol/widget/apply_bounds.hpp>
#include <bim/axmol/widget/context.hpp>
#include <bim/axmol/widget/hide_while_visible.hpp>
#include <bim/axmol/widget/shader_catalog.hpp>
#include <bim/axmol/widget/ui/tiling.hpp>

#include <bim/game/arena.hpp>
#include <bim/game/cell_edge.hpp>
#include <bim/game/cell_neighborhood.hpp>
#include <bim/game/component/animation_state.hpp>
#include <bim/game/component/bomb.hpp>
#include <bim/game/component/bomb_power_up.hpp>
#include <bim/game/component/clock.hpp>
#include <bim/game/component/falling_block.hpp>
#include <bim/game/component/flame.hpp>
#include <bim/game/component/flame_power_up.hpp>
#include <bim/game/component/fog_of_war.hpp>
#include <bim/game/component/fractional_position_on_grid.hpp>
#include <bim/game/component/game_clock.hpp>
#include <bim/game/component/invincibility_state.hpp>
#include <bim/game/component/invisibility_power_up.hpp>
#include <bim/game/component/invisibility_state.hpp>
#include <bim/game/component/layer_front.hpp>
#include <bim/game/component/layer_zero.hpp>
#include <bim/game/component/player.hpp>
#include <bim/game/component/position_on_grid.hpp>
#include <bim/game/component/shield.hpp>
#include <bim/game/component/shield_power_up.hpp>
#include <bim/game/component/timer.hpp>
#include <bim/game/component/wall.hpp>
#include <bim/game/constant/bomb_near_explosion_duration.hpp>
#include <bim/game/constant/default_arena_size.hpp>
#include <bim/game/constant/falling_block_duration.hpp>
#include <bim/game/constant/fence_count_ratio.hpp>
#include <bim/game/constant/max_bomb_count_per_player.hpp>
#include <bim/game/constant/max_player_count.hpp>
#include <bim/game/contest.hpp>
#include <bim/game/level_generation.hpp>
#include <bim/game/static_wall.hpp>

#include <bim/assert.hpp>
#include <bim/assume.hpp>
#include <bim/bit_map.impl.hpp>
#include <bim/table_2d.hpp>
#include <bim/tracy.hpp>

#define x_widget_scope bim::axmol::app::arena::
#define x_widget_type_name controls
#define x_widget_controls                                                     \
  x_widget(bim::axmol::widget::tiling, background) x_widget(ax::Node, arena)  \
      x_widget(ax::Node, fog)
#include <bim/axmol/widget/implement_controls_struct.hpp>

#include <axmol/2d/Sprite.h>
#include <axmol/2d/SpriteFrame.h>
#include <axmol/2d/SpriteFrameCache.h>
#include <axmol/renderer/backend/ProgramState.h>

#include <entt/entity/registry.hpp>

template <typename T>
static void hide_all(const std::vector<T*>& nodes)
{
  for (T* const n : nodes)
    n->setVisible(false);
}

static void alloc_assets(std::vector<ax::Sprite*>& out,
                         const bim::axmol::widget::context& context,
                         std::size_t count,
                         const iscool::style::declaration& style,
                         ax::Node& parent)
{
  bim::axmol::app::alloc_assets(out, context, count, style, parent);
  hide_all(out);
}

static bim::game::cell_neighborhood
canonicalize_neighborhood(bim::game::cell_neighborhood n)
{
  // If there is no neighbor on the left, we don't care if there is a neighbor
  // on the top-left and bottom-left corner. The left edge covers the corners.
  if (!(n & bim::game::cell_neighborhood::left))
    n &= ~(bim::game::cell_neighborhood::down_left
           | bim::game::cell_neighborhood::up_left);

  if (!(n & bim::game::cell_neighborhood::right))
    n &= ~(bim::game::cell_neighborhood::down_right
           | bim::game::cell_neighborhood::up_right);

  if (!(n & bim::game::cell_neighborhood::up))
    n &= ~(bim::game::cell_neighborhood::up_left
           | bim::game::cell_neighborhood::up_right);

  if (!(n & bim::game::cell_neighborhood::down))
    n &= ~(bim::game::cell_neighborhood::down_left
           | bim::game::cell_neighborhood::down_right);

  return n;
}

static void neighborhood_to_string(char* buffer,
                                   bim::game::cell_neighborhood n)
{
  const int s = sizeof(n) * 8;
  const bim::game::cell_neighborhood mask =
      (bim::game::cell_neighborhood)(1 << (s - 1));

  for (int i = 0; i != s; ++i)
    buffer[i] = '0' + bool(n & (mask >> i));
}

template class bim::axmol::ref_ptr<bim::axmol::app::arena>;

bim::axmol::ref_ptr<bim::axmol::app::arena>
bim::axmol::widget::factory<bim::axmol::app::arena>::create(
    const bim::axmol::widget::context& widget_context,
    const iscool::style::declaration& style)
{
  return dynamic_cast<bim::axmol::app::arena*>(
      widget_context.factory.create("arena", widget_context, style).get());
}

struct bim::axmol::app::arena::fence
{
  std::uint8_t x;
  std::uint8_t y;
  bim::game::cell_edge edge;
};

bim::axmol::app::arena* bim::axmol::app::arena::create(
    const bim::axmol::widget::context& widget_context,
    const iscool::style::declaration& style,
    const animation_bindings& animation_bindings)
{
  arena* const result = new arena(widget_context, style, animation_bindings);
  result->autorelease();
  result->init();

  return result;
}

bim::axmol::app::arena::arena(
    const bim::axmol::widget::context& widget_context,
    const iscool::style::declaration& style,
    const animation_bindings& animation_bindings)
  : m_context(widget_context)
  , m_controls(widget_context, *style.get_declaration("widgets"))
  , m_style_bounds(*style.get_declaration("bounds"))
  , m_animation_bindings(&animation_bindings)
  , m_contest(nullptr)
  , m_arena_width_in_blocks(*style.get_number("arena-width-in-blocks"))
  , m_layout_dirty(false)
{
  ::alloc_assets(m_players, widget_context, bim::game::g_max_player_count,
                 *style.get_declaration("player"), *m_controls->arena);

  {
    ax::backend::Program* const program =
        widget_context.shaders.find("player");

    for (int i = 0; i != bim::game::g_max_player_count; ++i)
      {
        ax::backend::ProgramState* const program_state =
            new ax::backend::ProgramState(program);
        program_state->autorelease();

        const ax::backend::UniformLocation blue_cyan_uniform =
            program_state->getUniformLocation("blue_cyan_rotation");

        static constexpr ax::Vec2 blue_cyan_rotation[] = {
          { 0.0f, 0.0f },
          { -110.0f, -80.0f },
          { 80.0f, 90.0f },
          { 135.0f, 160.0f },
        };

        const ax::Vec2& rotation = blue_cyan_rotation[i];
        program_state->setUniform(blue_cyan_uniform, &rotation,
                                  sizeof(rotation));
        program_state->updateBatchId();

        m_players[i]->setProgramState(program_state);
        m_players[i]->setVisible(false);
        m_controls->arena->addChild(m_players[i]);
      }
  }

  constexpr int inner_width = bim::game::g_default_arena_width - 2;
  constexpr int inner_height = bim::game::g_default_arena_height - 2;

  ::alloc_assets(
      m_static_walls[(std::size_t)bim::game::cell_neighborhood::none],
      widget_context, inner_width * inner_height,
      *style.get_declaration("static-wall"), *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(std::size_t)(bim::game::cell_neighborhood::all
                                   & ~bim::game::cell_neighborhood::down)],
      widget_context, inner_width, *style.get_declaration("arena-border.top"),
      *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(std::size_t)(bim::game::cell_neighborhood::all
                                   & ~bim::game::cell_neighborhood::up)],
      widget_context, inner_width,
      *style.get_declaration("arena-border.bottom"), *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(std::size_t)(bim::game::cell_neighborhood::all
                                   & ~bim::game::cell_neighborhood::right)],
      widget_context, inner_height,
      *style.get_declaration("arena-border.left"), *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(std::size_t)(bim::game::cell_neighborhood::all
                                   & ~bim::game::cell_neighborhood::left)],
      widget_context, inner_height,
      *style.get_declaration("arena-border.right"), *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(
          std::size_t)(bim::game::cell_neighborhood::all
                       & ~bim::game::cell_neighborhood::down_right)],
      widget_context, 1, *style.get_declaration("arena-border.top-left"),
      *m_controls->arena);
  ::alloc_assets(m_static_walls[(
                     std::size_t)(bim::game::cell_neighborhood::all
                                  & ~bim::game::cell_neighborhood::down_left)],
                 widget_context, 1,
                 *style.get_declaration("arena-border.top-right"),
                 *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(std::size_t)(bim::game::cell_neighborhood::all
                                   & ~bim::game::cell_neighborhood::up_right)],
      widget_context, 1, *style.get_declaration("arena-border.bottom-left"),
      *m_controls->arena);
  ::alloc_assets(
      m_static_walls[(std::size_t)(bim::game::cell_neighborhood::all
                                   & ~bim::game::cell_neighborhood::up_left)],
      widget_context, 1, *style.get_declaration("arena-border.bottom-right"),
      *m_controls->arena);

  constexpr int max_fence_count =
      inner_width * inner_height / bim::game::g_fence_count_ratio;
  ::alloc_assets(m_fence_assets[bim::game::cell_edge::left], widget_context,
                 max_fence_count, *style.get_declaration("fence.left"),
                 *m_controls->arena);
  ::alloc_assets(m_fence_assets[bim::game::cell_edge::right], widget_context,
                 max_fence_count, *style.get_declaration("fence.right"),
                 *m_controls->arena);
  ::alloc_assets(m_fence_assets[bim::game::cell_edge::up], widget_context,
                 max_fence_count, *style.get_declaration("fence.up"),
                 *m_controls->arena);
  ::alloc_assets(m_fence_assets[bim::game::cell_edge::down], widget_context,
                 max_fence_count, *style.get_declaration("fence.down"),
                 *m_controls->arena);

  constexpr int free_cell_count =
      (inner_width * inner_height) - (inner_width * inner_height) / 4;
  ::alloc_assets(m_falling_blocks, widget_context, free_cell_count,
                 *style.get_declaration("falling-block"), *m_controls->arena);
  ::alloc_assets(m_falling_blocks_shadows, widget_context, free_cell_count,
                 *style.get_declaration("falling-block-shadow"),
                 *m_controls->arena);
  ::alloc_assets(m_animation_sprites, widget_context, 2 * free_cell_count,
                 *style.get_declaration("animation"), *m_controls->arena);
  ::alloc_assets(m_bombs, widget_context,
                 bim::game::g_max_player_count
                     * bim::game::g_max_bomb_count_per_player,
                 *style.get_declaration("bomb"), *m_controls->arena);
  ::alloc_assets(m_flames, widget_context, free_cell_count,
                 *style.get_declaration("flame"), *m_controls->arena);
  ::alloc_assets(m_bomb_power_ups, widget_context,
                 bim::game::g_bomb_power_up_count_in_level,
                 *style.get_declaration("power-up-bomb"), *m_controls->arena);
  ::alloc_assets(m_flame_power_ups, widget_context,
                 bim::game::g_flame_power_up_count_in_level,
                 *style.get_declaration("power-up-flame"), *m_controls->arena);
  ::alloc_assets(m_invisibility_power_ups, widget_context,
                 bim::game::g_invisibility_power_up_count_in_level,
                 *style.get_declaration("power-up-invisibility"),
                 *m_controls->arena);
  ::alloc_assets(m_shield_power_ups, widget_context,
                 bim::game::g_shield_power_up_count_in_level,
                 *style.get_declaration("power-up-shield"),
                 *m_controls->arena);
  ::alloc_assets(m_walls, widget_context, free_cell_count,
                 *style.get_declaration("wall"), *m_controls->arena);
  ::alloc_assets(m_fog_sprite, widget_context,
                 bim::game::g_default_arena_width
                     * bim::game::g_default_arena_height,
                 *style.get_declaration("fog-of-war"), *m_controls->fog);

  {
    ax::SpriteFrameCache& sprite_frames = *ax::SpriteFrameCache::getInstance();

    for (int i = 0;; ++i)
      {
        const iscool::optional<const std::string&> frame_name =
            style.get_string("roll-in-frame." + std::to_string(i));

        if (!frame_name)
          break;

        m_fog_roll_in_frame.emplace_back(
            sprite_frames.getSpriteFrameByName(*frame_name));
      }

    std::string sprite_frame_name = "sprites/fog/";
    const int name_offset = sprite_frame_name.size();
    sprite_frame_name += "00000000.png";
    char* const neighborhood_string = &sprite_frame_name[name_offset];

    for (int i = 0; i != bim::game::cell_neighborhood_layout_count; ++i)
      {
        neighborhood_to_string(
            neighborhood_string,
            canonicalize_neighborhood((bim::game::cell_neighborhood)i));
        m_fog_frame[i] = bim::axmol::ref_ptr<ax::SpriteFrame>(
            sprite_frames.getSpriteFrameByName(sprite_frame_name));
        bim_assert(m_fog_frame[i] != nullptr);
      }
  }

  ax::backend::Program* const shine = widget_context.shaders.find("shine");

  create_power_up_shader(m_bomb_power_ups, *shine);
  create_power_up_shader(m_flame_power_ups, *shine);
  create_power_up_shader(m_invisibility_power_ups, *shine);
  create_power_up_shader(m_shield_power_ups, *shine);
}

bim::axmol::app::arena::~arena() = default;

void bim::axmol::app::arena::setContentSize(const ax::Size& size)
{
  if (size == getContentSize())
    return;

  ax::Node::setContentSize(size);

  if ((size.width == 0) && (size.height == 0))
    return;

  m_layout_dirty = true;

  if (!isRunning())
    return;

  update_layout();
}

void bim::axmol::app::arena::prepare(std::uint8_t player_index,
                                     std::uint8_t player_count,
                                     const bim::game::contest& contest)
{
  m_local_player_index = player_index;
  m_displayed_player = player_index;
  m_contest = &contest;

  const bim::game::arena& arena = m_contest->arena();
  m_fences.clear();
  for (std::uint8_t y = 0, h = arena.height(); y != h; ++y)
    for (std::uint8_t x = 0, w = arena.width(); x != w; ++x)
      {
        const bim::game::cell_edge e = arena.fences(x, y);
        if (e != bim::game::cell_edge::none)
          m_fences.emplace_back(x, y, e);
      }

  m_z_order.resize(arena.height());

  // Hide all assets
  hide_all(m_players);
  hide_all(m_falling_blocks);
  hide_all(m_falling_blocks_shadows);
  hide_all(m_animation_sprites);
  hide_all(m_bombs);
  hide_all(m_flames);
  hide_all(m_bomb_power_ups);
  hide_all(m_flame_power_ups);
  hide_all(m_invisibility_power_ups);
  hide_all(m_shield_power_ups);
  hide_all(m_walls);
  hide_all(m_fog_sprite);

  for (int i = 0; i != bim::game::cell_edge_count; ++i)
    hide_all(m_fence_assets[(bim::game::cell_edge)(1 << i)]);

  reset_z_order();
  m_animation_sprite_index = 0;

  display_animations<bim::game::layer_zero>();
  display_players();
  display_static_walls();
  display_fog();

  m_controls->background->set_node_width_in_tiles(arena.width());
}

void bim::axmol::app::arena::refresh()
{
  ZoneScoped;

  update_shader_time();
  refresh_display();
}

ax::Vec2 bim::axmol::app::arena::player_to_world_space() const
{
  const ax::Sprite& player = *m_players[m_local_player_index];

  return player.convertToWorldSpace(player.getContentSize() / 2);
}

bool bim::axmol::app::arena::init()
{
  if (!ax::Node::init())
    return false;

  bim::axmol::widget::add_group_as_children(*this, m_controls->all_nodes);

  return true;
}

void bim::axmol::app::arena::onEnter()
{
  ax::Node::onEnter();

  const ax::Size s = getContentSize();

  if ((s.width == 0) && (s.height == 0))
    return;

  update_layout();
}

void bim::axmol::app::arena::update_layout()
{
  if (!m_layout_dirty || !isRunning())
    return;

  m_layout_dirty = false;

  bim::axmol::widget::apply_bounds(m_context, m_controls->all_nodes,
                                   m_style_bounds);

  const ax::Vec2 arena_view_size = getContentSize();

  const float block_size = arena_view_size.x / m_arena_width_in_blocks;
  m_display_config = arena_display_config{ .block_size = block_size,
                                           .view_height = arena_view_size.y };

  for (const std::vector<ax::Sprite*>& walls : m_static_walls)
    resize_to_block_width(walls);

  resize_to_block_width(m_players);
  resize_to_block_width(m_falling_blocks);
  resize_to_block_width(m_falling_blocks_shadows);
  resize_to_block_width(m_animation_sprites);
  resize_to_block_width(m_flames);
  resize_to_block_width(m_bombs);
  resize_to_block_width(m_bomb_power_ups);
  resize_to_block_width(m_flame_power_ups);
  resize_to_block_width(m_invisibility_power_ups);
  resize_to_block_width(m_shield_power_ups);
  resize_to_block_width(m_walls);
  resize_to_block_width(m_fog_sprite);

  for (int i = 0; i != bim::game::cell_edge_count; ++i)
    resize_to_block_width(m_fence_assets[(bim::game::cell_edge)(1 << i)]);
}

void bim::axmol::app::arena::create_power_up_shader(
    std::vector<ax::Sprite*>& sprites, ax::backend::Program& p)
{
  bim_assume(!sprites.empty());

  ax::backend::ProgramState* ps = new ax::backend::ProgramState(&p);
  ps->autorelease();

  const ax::Sprite& ref = *sprites[0];

  {
    const ax::backend::UniformLocation location =
        ps->getUniformLocation("sprite_rect");
    const ax::Rect sprite_rect = ref.getTextureRect();
    const ax::Vec4 v4(sprite_rect.origin.x, sprite_rect.origin.y,
                      sprite_rect.size.width, sprite_rect.size.height);
    ps->setUniform(location, &v4, sizeof(v4));
  }

  {
    const ax::backend::UniformLocation location =
        ps->getUniformLocation("texture_size");
    const ax::Vec2 texture_size = ref.getTexture()->getContentSize();
    ps->setUniform(location, &texture_size, sizeof(texture_size));
  }

  ps->updateBatchId();

  for (ax::Sprite* s : sprites)
    s->setProgramState(ps);

  m_shader_programs.push_back(ps);
  m_time_uniform.push_back(ps->getUniformLocation("time"));
}

void bim::axmol::app::arena::update_shader_time() const
{
  const entt::registry& r = m_contest->registry();
  const entt::entity e =
      r.view<bim::game::clock, bim::game::game_clock>().front();

  const std::chrono::nanoseconds dt = r.get<bim::game::clock>(e).date;
  const float t =
      std::chrono::duration_cast<std::chrono::duration<float>>(dt).count();

  for (size_t i = 0, n = m_shader_programs.size(); i != n; ++i)
    m_shader_programs[i]->setUniform(m_time_uniform[i], &t, sizeof(t));
}

template <typename T>
void bim::axmol::app::arena::resize_to_block_width(
    const std::vector<T*>& nodes) const
{
  resize_to_block_width(std::span<T* const>(nodes));
}

template <typename T>
void bim::axmol::app::arena::resize_to_block_width(
    std::span<T* const> nodes) const
{
  if (nodes.empty())
    return;

  const ax::Vec2 initial_size = nodes[0]->getContentSize();
  const float height_ratio = initial_size.y / initial_size.x;
  const ax::Vec2 size(m_display_config.block_size,
                      m_display_config.block_size * height_ratio);

  for (T* n : nodes)
    n->setContentSize(size);
}

void bim::axmol::app::arena::reset_z_order()
{
  ZoneScoped;

  for (std::size_t i = 0, n = m_z_order.size(); i != n; ++i)
    m_z_order[i] = i * 1000;
}

void bim::axmol::app::arena::refresh_display()
{
  ZoneScopedC(0x3644a0);

  m_animation_sprite_index = 0;

  reset_z_order();
  display_fences(bim::game::cell_edge::all & ~bim::game::cell_edge::down);
  display_animations<bim::game::layer_zero>();
  display_bombs();
  display_flames();
  display_power_ups<bim::game::bomb_power_up>(m_bomb_power_ups);
  display_power_ups<bim::game::flame_power_up>(m_flame_power_ups);
  display_power_ups<bim::game::invisibility_power_up>(
      m_invisibility_power_ups);
  display_power_ups<bim::game::shield_power_up>(m_shield_power_ups);
  display_players();
  display_animations<bim::game::layer_front>();
  display_fences(bim::game::cell_edge::down);

  display_static_walls();
  display_walls();
  display_falling_blocks();
  display_fog();

  bim::axmol::widget::hide_while_visible(m_animation_sprites,
                                         m_animation_sprite_index);
}

void bim::axmol::app::arena::display_static_walls()
{
  ZoneScoped;

  const bim::game::arena& arena = m_contest->arena();
  std::array<std::size_t, bim::game::cell_neighborhood_layout_count>
      asset_index{};

  for (const bim::game::static_wall& wall : arena.static_walls())
    {
      const std::size_t n = (std::size_t)wall.neighbors;
      std::size_t& i = asset_index[n];

      if (i == m_static_walls[n].size())
        continue;

      display_at(wall.y, *m_static_walls[n][i],
                 m_display_config.grid_position_to_displayed_block_center(
                     wall.x, wall.y));
      ++i;
    }

  for (std::size_t i = 0; i != asset_index.size(); ++i)
    bim::axmol::widget::hide_while_visible(m_static_walls[i], asset_index[i]);
}

void bim::axmol::app::arena::display_walls()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();
  std::size_t asset_index = 0;

  registry.view<bim::game::position_on_grid, bim::game::wall>().each(
      [this, &asset_index](const bim::game::position_on_grid& p) -> void
        {
          display_at(p.y, *m_walls[asset_index],
                     m_display_config.grid_position_to_displayed_block_center(
                         p.x, p.y));
          ++asset_index;
        });

  bim::axmol::widget::hide_while_visible(m_walls, asset_index);
}

void bim::axmol::app::arena::display_fences(bim::game::cell_edge mask)
{
  ZoneScoped;

  bim::bit_map<bim::game::cell_edge, std::size_t, bim::game::cell_edge_count>
      asset_index{};

  for (const fence& f : m_fences)
    if (!!(f.edge & mask))
      {
        std::size_t& i = asset_index[f.edge];

        if (i == m_fence_assets[f.edge].size())
          continue;

        display_at(f.y, *m_fence_assets[f.edge][i],
                   m_display_config.grid_position_to_displayed_block_center(
                       f.x, f.y));
        ++i;
      }

  for (std::size_t i = 0; i != bim::game::cell_edge_count; ++i)
    {
      const bim::game::cell_edge e = (bim::game::cell_edge)(1 << i);

      if (!!(e & mask))
        bim::axmol::widget::hide_while_visible(m_fence_assets[e],
                                               asset_index[e]);
    }
}

void bim::axmol::app::arena::display_falling_blocks()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();
  std::size_t asset_index = 0;

  registry
      .view<bim::game::position_on_grid, bim::game::falling_block,
            bim::game::timer>()
      .each(
          [this, &asset_index](const bim::game::position_on_grid& p,
                               const bim::game::timer& t) -> void
            {
              const ax::Vec2 start =
                  m_display_config.grid_position_to_displayed_block_center(
                      p.x, p.y - 1);
              const ax::Vec2 end =
                  m_display_config.grid_position_to_displayed_block_center(
                      p.x, p.y);
              const float remaining_ratio =
                  std::chrono::duration_cast<std::chrono::duration<float>>(
                      t.duration)
                      .count()
                  / std::chrono::duration_cast<std::chrono::duration<float>>(
                        bim::game::g_falling_block_duration)
                        .count();
              const ax::Vec2 display_position(
                  start + (end - start) * (1 - remaining_ratio));

              display_at(p.y, *m_falling_blocks_shadows[asset_index], end);
              display_at(p.y, *m_falling_blocks[asset_index],
                         display_position);
              ++asset_index;
            });

  bim::axmol::widget::hide_while_visible(m_falling_blocks, asset_index);
  bim::axmol::widget::hide_while_visible(m_falling_blocks_shadows,
                                         asset_index);
}

template <typename Layer>
void bim::axmol::app::arena::display_animations()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();

  registry
      .view<bim::game::position_on_grid, bim::game::animation_state, Layer>()
      .each(
          [this](const bim::game::position_on_grid& p,
                 const bim::game::animation_state& state) -> void
            {
              ax::Sprite& s = *m_animation_sprites[m_animation_sprite_index];
              m_animation_bindings->apply(s, state);

              display_at(
                  p.y, s,
                  m_display_config.grid_position_to_displayed_block_center(
                      p.x, p.y));
              ++m_animation_sprite_index;
            });
}

void bim::axmol::app::arena::display_players()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();

  bool local_still_alive = false;

  for (const auto& [_, p] : registry.view<bim::game::player>().each())
    if (p.index == m_local_player_index)
      {
        local_still_alive = true;
        break;
      }

  for (ax::Sprite* const p : m_players)
    p->setVisible(false);

  registry
      .view<bim::game::player, bim::game::fractional_position_on_grid,
            bim::game::animation_state>()
      .each(
          [this,
           local_still_alive](entt::entity e, const bim::game::player& player,
                              const bim::game::fractional_position_on_grid& p,
                              const bim::game::animation_state& a) -> void
            {
              display_player(local_still_alive, e, player, p, a);
            });
}

void bim::axmol::app::arena::display_player(
    bool local_still_alive, entt::entity e, const bim::game::player& player,
    const bim::game::fractional_position_on_grid& p,
    const bim::game::animation_state& a)
{
  const entt::registry& registry = m_contest->registry();
  ax::Sprite& w = *m_players[player.index];

  display_at(
      p.grid_aligned_y(), w,
      m_display_config.grid_position_to_display(p.x_float(), p.y_float()));

  m_animation_bindings->apply_player(w, bim::game::has_shield(registry, e), a);

  std::uint8_t opacity;

  const bool is_invisible = bim::game::is_invisible(registry, e);

  if (is_invisible)
    opacity =
        127 * (player.index == m_local_player_index || !local_still_alive);
  else
    {
      const bim::game::invincibility_state* const invincibility =
          registry.try_get<bim::game::invincibility_state>(e);

      if (invincibility)
        {
          const std::size_t ms = registry.storage<bim::game::timer>()
                                     ->get(invincibility->entity)
                                     .duration.count();
          opacity = (255 >> ((ms & (1 << 7)) >> 6));
        }
      else
        opacity = 255;
    }

  w.setOpacity(opacity);
}

void bim::axmol::app::arena::display_bombs()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();
  std::size_t asset_index = 0;

  registry
      .view<bim::game::position_on_grid, bim::game::bomb, bim::game::timer>()
      .each(
          [this, &asset_index](const bim::game::position_on_grid& p,
                               const bim::game::bomb&,
                               const bim::game::timer& t) -> void
            {
              ax::Sprite& s = *m_bombs[asset_index];

              display_at(
                  p.y, s,
                  m_display_config.grid_position_to_displayed_block_center(
                      p.x, p.y));

              const size_t f =
                  (t.duration > bim::game::g_bomb_near_explosion_duration)
                      ? 300
                      : 100;

              if (t.duration.count() / f % 2 == 0)
                s.setScale(1.1);
              else
                s.setScale(1);

              ++asset_index;
            });

  bim::axmol::widget::hide_while_visible(m_bombs, asset_index);
}

void bim::axmol::app::arena::display_flames()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();
  std::size_t asset_index = 0;

  registry
      .view<bim::game::position_on_grid, bim::game::flame,
            bim::game::animation_state>()
      .each(
          [this, &asset_index](const bim::game::position_on_grid& p,
                               const bim::game::flame& f,
                               const bim::game::animation_state& a) -> void
            {
              ax::Sprite& s = *m_flames[asset_index];
              m_animation_bindings->apply(s, f, a);

              display_at(
                  p.y, s,
                  m_display_config.grid_position_to_displayed_block_center(
                      p.x, p.y));

              ++asset_index;
            });

  bim::axmol::widget::hide_while_visible(m_flames, asset_index);
}

template <typename T>
void bim::axmol::app::arena::display_power_ups(
    const std::vector<ax::Sprite*>& assets)
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();
  std::size_t asset_index = 0;

  registry.view<bim::game::position_on_grid, T>().each(
      [this, &assets,
       &asset_index](const bim::game::position_on_grid& p) -> void
        {
          display_at(p.y, *assets[asset_index],
                     m_display_config.grid_position_to_displayed_block_center(
                         p.x, p.y));
          ++asset_index;
        });

  bim::axmol::widget::hide_while_visible(assets, asset_index);
}

void bim::axmol::app::arena::display_fog()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();

  // Ensure that the displayed player is still there, and pick another player
  // otherwise.
  std::uint8_t player_index = 0;

  for (const auto& [_, p] : registry.view<bim::game::player>().each())
    if (p.index == m_displayed_player)
      {
        player_index = p.index;
        break;
      }
    else
      player_index = std::max(player_index, p.index);

  const float sprite_opacity =
      (player_index == m_displayed_player) ? 255 : 128;

  std::size_t asset_index = 0;

  const bim::table_2d<bim::game::fog_of_war*>& fog_map =
      m_contest->fog_map(player_index);

  for (std::size_t y = 0, h = fog_map.height(); y != h; ++y)
    for (std::size_t x = 0, w = fog_map.width(); x != w; ++x)
      {
        const bim::game::fog_of_war* const fog = fog_map(x, y);

        if (!fog)
          continue;

        ax::Sprite& s = *m_fog_sprite[asset_index];

        if (fog->opacity == 0)
          {
            s.setVisible(false);
            ++asset_index;
            continue;
          }

        s.setOpacity(sprite_opacity);

        if (fog->opacity == bim::game::fog_of_war::full_opacity)
          s.setSpriteFrame(m_fog_frame[(std::size_t)fog->neighborhood].get());
        else
          s.setSpriteFrame(
              m_fog_roll_in_frame[m_fog_roll_in_frame.size() * fog->opacity
                                  / bim::game::fog_of_war::full_opacity]
                  .get());

        display_at(
            y, s,
            m_display_config.grid_position_to_displayed_block_center(x, y));

        ++asset_index;
      }

  bim::axmol::widget::hide_while_visible(m_fog_sprite, asset_index);
}

void bim::axmol::app::arena::display_at(std::size_t arena_y, ax::Node& node,
                                        const ax::Vec2& position)
{
  node.setPosition(position);
  node.setVisible(true);

  bim_assert(arena_y < m_z_order.size());
  node.setLocalZOrder(m_z_order[arena_y]);
  ++m_z_order[arena_y];
}
