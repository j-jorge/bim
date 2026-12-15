// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/screen/online_game.hpp>

#include <bim/axmol/app/application_event_dispatcher.hpp>
#include <bim/axmol/app/widget/arena.hpp>

#include <bim/axmol/widget/apply_bounds.hpp>
#include <bim/axmol/widget/apply_display.hpp>
#include <bim/axmol/widget/context.hpp>
#include <bim/axmol/widget/named_node_group.hpp>
#include <bim/axmol/widget/ui/button.hpp>
#include <bim/axmol/widget/ui/peephole.hpp>
#include <bim/axmol/widget/ui/soft_pad.hpp>
#include <bim/axmol/widget/ui/soft_stick.hpp>

#include <bim/app/preference/controls.hpp>

#include <bim/net/contest_runner.hpp>
#include <bim/net/exchange/game_launch_event.hpp>
#include <bim/net/exchange/game_update_exchange.hpp>
#include <bim/net/session_handler.hpp>

#include <bim/game/component/game_timer.hpp>
#include <bim/game/component/player_action_queue.hpp>
#include <bim/game/component/player_movement.hpp>
#include <bim/game/component/timer.hpp>
#include <bim/game/contest.hpp>
#include <bim/game/player_action.hpp>

#include <bim/tracy.hpp>

#include <iscool/schedule/delayed_call.hpp>
#include <iscool/signals/implement_signal.hpp>
#include <iscool/system/haptic_feedback.hpp>
#include <iscool/time/monotonic_now.hpp>

#include <axmol/2d/Label.h>

#include <bim/axmol/input/key_observer_handle.impl.hpp>
#include <bim/axmol/input/observer/keyboard_gamepad.hpp>

#define x_widget_scope bim::axmol::app::online_game::
#define x_widget_type_name controls
#define x_widget_controls                                                     \
  x_widget(bim::axmol::app::arena, arena) x_widget(ax::Node, control_panel)   \
      x_widget(bim::axmol::widget::soft_stick, joystick)                      \
          x_widget(bim::axmol::widget::soft_pad, directional_pad)             \
              x_widget(bim::axmol::widget::button, bomb_button)               \
                  x_widget(ax::Label, timer)                                  \
                      x_widget(bim::axmol::widget::peephole, peephole)
#include <bim/axmol/widget/implement_controls_struct.hpp>

#include <axmol/base/Director.h>

#include <entt/entity/registry.hpp>

#include <fmt/format.h>

IMPLEMENT_SIGNAL(bim::axmol::app::online_game, game_over, m_game_over)

bim::axmol::app::online_game::online_game(
    const context& context, const iscool::style::declaration& style)
  : m_context(context)
  , m_controls(*context.get_widget_context(),
               *style.get_declaration("widgets"))
  , m_keyboard_gamepad(ax::EventKeyboard::KeyCode::KEY_UP_ARROW,
                       ax::EventKeyboard::KeyCode::KEY_DOWN_ARROW,
                       ax::EventKeyboard::KeyCode::KEY_RIGHT_ARROW,
                       ax::EventKeyboard::KeyCode::KEY_LEFT_ARROW,
                       ax::EventKeyboard::KeyCode::KEY_SPACE)
  , m_style_pad_on_the_left(*style.get_declaration("bounds.d-pad-on-the-left"))
  , m_style_pad_on_the_right(
        *style.get_declaration("bounds.d-pad-on-the-right"))
  , m_style_use_joystick(*style.get_declaration("display.use-joystick"))
  , m_style_use_d_pad(*style.get_declaration("display.use-d-pad"))
  , m_style_player{ &*style.get_declaration("display.player-1"),
                    &*style.get_declaration("display.player-2"),
                    &*style.get_declaration("display.player-3"),
                    &*style.get_declaration("display.player-4") }
{
  // The control panel fills the space below the arena. Its size will be
  // adjusted when the screen is added in the scene.
  m_controls->control_panel->setAnchorPoint(ax::Vec2(0.5, 0));

  m_controls->peephole->connect_to_shown(
      [this]() -> void
        {
          m_update_exchange->start();
        });

  const auto request_drop_bomb = [this]()
    {
      m_bomb_drop_requested = true;
    };

  m_controls->bomb_button->connect_to_pressed(request_drop_bomb);
  m_controls->bomb_button->cancel_on_swipe(false);

  m_inputs.push_back(m_controls->bomb_button->input_node());
  m_inputs.push_back(m_controls->joystick->input_node());
  m_inputs.push_back(m_controls->directional_pad->input_node());
  m_inputs.push_back(m_keyboard_gamepad);

  m_keyboard_gamepad->connect_to_action(request_drop_bomb);

  m_controls->directional_pad->connect_to_pressed(
      [haptic = context.get_haptic_feedback()]() -> void
        {
          haptic->click();
        });

  TracyPlotConfig("Entities", tracy::PlotFormatType::Number, true, false, 0);
}

bim::axmol::app::online_game::~online_game() = default;

bim::axmol::input::node_reference
bim::axmol::app::online_game::input_node() const
{
  return m_inputs.root();
}

const bim::axmol::widget::named_node_group&
bim::axmol::app::online_game::nodes() const
{
  return m_controls->all_nodes;
}

void bim::axmol::app::online_game::attached()
{
  const ax::Node& arena = *m_controls->arena;
  const ax::Vec2 arena_view_size = arena.getContentSize();
  const ax::Vec2 arena_anchor_point = arena.getAnchorPoint();

  // Adjust the control panel to fill the space below the arena.
  m_controls->control_panel->setPosition(
      ax::Vec2(arena.getPosition().x - arena_anchor_point.x * arena_view_size.x
                   + arena_view_size.x / 2,
               0));
  m_controls->control_panel->setContentSize(ax::Vec2(
      arena_view_size.x,
      arena.getPosition().y - arena_anchor_point.y * arena_view_size.y));
}

void bim::axmol::app::online_game::displaying(
    const bim::net::game_launch_event& event)
{
  m_bomb_drop_requested = false;
  m_controls->bomb_button->enable(false);
  m_keyboard_gamepad->enable(false);

  configure_direction_pad();

  bim::axmol::widget::apply_display(
      m_context.get_widget_context()->style_cache, m_controls->all_nodes,
      *m_style_player[event.player_index]);

  m_contest = std::make_unique<bim::game::contest>(
      *m_context.get_game_context(), event.fingerprint);
  m_game_channel = std::make_unique<iscool::net::message_channel>(
      m_context.get_session_handler()->message_stream(),
      m_context.get_session_handler()->session_id(), event.channel);

  const int player_count = event.fingerprint.player_count;

  m_update_exchange = std::make_unique<bim::net::game_update_exchange>(
      *m_game_channel, player_count);
  m_update_exchange->connect_to_started(
      [this]() -> void
        {
          m_controls->peephole->reveal();
          m_controls->bomb_button->enable(true);
          m_keyboard_gamepad->enable(true);
          m_last_tick_date =
              iscool::time::monotonic_now<std::chrono::nanoseconds>();
          m_context.get_event_dispatcher()->dispatch("game-started");
          schedule_tick();
        });
  m_contest_runner = std::make_unique<bim::net::contest_runner>(
      *m_contest, *m_update_exchange, event.player_index, player_count);

  m_local_player_index = event.player_index;

  m_controls->arena->prepare(event.player_index, player_count, *m_contest);

  m_controls->peephole->prepare(m_controls->arena->player_to_world_space());

  m_controls->timer->setString("BIM!");
}

void bim::axmol::app::online_game::displayed()
{
  if (m_use_stick)
    m_controls->joystick->ready();

  m_controls->peephole->show();
}

void bim::axmol::app::online_game::closing()
{
  stop();
}

void bim::axmol::app::online_game::configure_direction_pad()
{
  const bool pad_on_the_left =
      bim::app::direction_pad_on_the_left(*m_context.get_local_preferences());

  bim::axmol::widget::apply_bounds(
      *m_context.get_widget_context(), m_controls->all_nodes,
      pad_on_the_left ? m_style_pad_on_the_left : m_style_pad_on_the_right);
  m_use_stick = bim::app::direction_pad_kind_is_stick(
      *m_context.get_local_preferences());

  if (m_use_stick)
    m_controls->joystick->set_layout_on_the_left(pad_on_the_left);

  bim::axmol::widget::apply_display(
      m_context.get_widget_context()->style_cache, m_controls->all_nodes,
      m_use_stick ? m_style_use_joystick : m_style_use_d_pad);
}

void bim::axmol::app::online_game::schedule_tick()
{
  const std::chrono::nanoseconds update_interval =
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::duration<float>(
              ax::Director::getInstance()->getAnimationInterval()));

  m_tick_connection = iscool::schedule::delayed_call(
      [this]() -> void
        {
          tick();
        },
      update_interval);
}

void bim::axmol::app::online_game::tick()
{
  ZoneScoped;

  const std::chrono::nanoseconds now =
      iscool::time::monotonic_now<std::chrono::nanoseconds>();
  const std::chrono::nanoseconds runner_step = now - m_last_tick_date;

  std::chrono::nanoseconds final_step;

  const int ticks_ahead =
      m_contest_runner->local_tick() - m_contest_runner->confirmed_tick();

  const int max_ticks_ahead = bim::game::player_action_queue::queue_size;

  if (ticks_ahead <= max_ticks_ahead)
    final_step = runner_step;
  else
    {
      // Slow the game if the player is far ahead the shared state.
      const int delta_tick = ticks_ahead - max_ticks_ahead;
      const std::chrono::nanoseconds adjusted_step =
          runner_step - runner_step * delta_tick / (3 * max_ticks_ahead);

      final_step =
          std::max(2 * runner_step / 3, std::min(adjusted_step, runner_step));
    }

  const bim::game::contest_result result = m_contest_runner->run(final_step);

  m_last_tick_date = now;

  apply_inputs();
  refresh_display();

  TracyPlot("Entities",
            (std::int64_t)m_contest->registry().view<entt::entity>().size());

  if (result.still_running())
    schedule_tick();
  else
    {
      stop();
      m_game_over(result);
    }
}

void bim::axmol::app::online_game::apply_inputs()
{
  bim::game::player_action* player_action =
      bim::game::find_player_action_by_index(m_contest->registry(),
                                             m_local_player_index);

  if (player_action == nullptr)
    return;

  const ax::Vec2 input_direction[] = {
    m_controls->joystick->drag(), m_controls->directional_pad->direction(),
    ax::Vec2(m_keyboard_gamepad->horizontal(), m_keyboard_gamepad->vertical())
  };

  ax::Vec2 drag = {};

  for (const ax::Vec2& d : input_direction)
    if (d != ax::Vec2::ZERO)
      {
        drag = d;
        break;
      }

  const float abs_x = std::abs(drag.x);
  const float abs_y = std::abs(drag.y);
  constexpr float move_threshold = 0.1;
  const float dx = (abs_x >= move_threshold) ? drag.x : 0;
  const float dy = (abs_y >= move_threshold) ? drag.y : 0;

  // Move either horizontally or vertically, but not both, as it tend to
  // produce unexpected turns on the grid layout of the game.
  if ((dx != 0) && (abs_x >= abs_y))
    {
      if (dx >= 0)
        player_action->movement = bim::game::player_movement::right;
      else
        player_action->movement = bim::game::player_movement::left;
    }
  else if (dy != 0)
    {
      if (dy >= 0)
        player_action->movement = bim::game::player_movement::up;
      else if (dy <= 0)
        player_action->movement = bim::game::player_movement::down;
    }

  if (m_bomb_drop_requested)
    {
      player_action->drop_bomb = true;
      m_bomb_drop_requested = false;
    }
}

void bim::axmol::app::online_game::refresh_display()
{
  ZoneScopedC(0x3644a0);

  m_controls->arena->refresh();

  display_main_timer();
}

void bim::axmol::app::online_game::display_main_timer()
{
  ZoneScoped;

  const entt::registry& registry = m_contest->registry();

  registry.view<bim::game::timer, bim::game::game_timer>().each(
      [this](const bim::game::timer& t) -> void
        {
          const int duration_in_second =
              std::chrono::duration_cast<std::chrono::seconds>(t.duration)
                  .count();

          const int seconds = duration_in_second % 60;
          const int minutes = duration_in_second / 60;

          m_controls->timer->setString(
              fmt::format("{:02}:{:02}", minutes, seconds));
        });
}

void bim::axmol::app::online_game::stop()
{
  m_tick_connection.disconnect();
  m_contest_runner.reset();
  m_update_exchange.reset();
  m_game_channel.reset();
  m_contest.reset();
}
