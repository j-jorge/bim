// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/screen/bot_game.hpp>

#include <bim/axmol/app/application_event_dispatcher.hpp>
#include <bim/axmol/app/widget/arena.hpp>

#include <bim/axmol/input/key_observer_handle.impl.hpp>
#include <bim/axmol/input/observer/single_key_observer.hpp>

#include <bim/axmol/widget/apply_bounds.hpp>
#include <bim/axmol/widget/apply_display.hpp>
#include <bim/axmol/widget/context.hpp>
#include <bim/axmol/widget/named_node_group.hpp>
#include <bim/axmol/widget/ui/button.hpp>

#include <bim/app/main_timer_display_string.hpp>

#include <bim/game/bot.hpp>
#include <bim/game/component/player_action.hpp>
#include <bim/game/contest.hpp>
#include <bim/game/contest_fingerprint.hpp>
#include <bim/game/contest_result.hpp>
#include <bim/game/player_action.hpp>

#include <bim/tracy.hpp>

#include <iscool/schedule/delayed_call.hpp>
#include <iscool/signals/implement_signal.hpp>
#include <iscool/time/monotonic_now.hpp>

#include <axmol/2d/Label.h>

#define x_widget_scope bim::axmol::app::bot_game::
#define x_widget_type_name controls
#define x_widget_controls                                                     \
  x_widget(bim::axmol::app::arena, arena)                                     \
      x_widget(bim::axmol::widget::button, back_button)                       \
          x_widget(ax::Label, timer)
#include <bim/axmol/widget/implement_controls_struct.hpp>

#include <axmol/base/Director.h>

#include <entt/entity/registry.hpp>

IMPLEMENT_SIGNAL(bim::axmol::app::bot_game, back, m_back)

bim::axmol::app::bot_game::bot_game(const context& context,
                                    const iscool::style::declaration& style)
  : m_context(context)
  , m_escape(ax::EventKeyboard::KeyCode::KEY_BACK)
  , m_controls(*context.get_widget_context(),
               *style.get_declaration("widgets"))
{
  m_inputs.push_back(m_escape);
  m_inputs.push_back(m_controls->back_button->input_node());

  m_escape->connect_to_released(
      [this]()
        {
          stop();
          m_back();
        });

  m_controls->back_button->connect_to_clicked(
      [this]()
        {
          stop();
          m_back();
        });

  TracyPlotConfig("Entities", tracy::PlotFormatType::Number, true, false, 0);
}

bim::axmol::app::bot_game::~bot_game() = default;

bim::axmol::input::node_reference bim::axmol::app::bot_game::input_node() const
{
  return m_inputs.root();
}

const bim::axmol::widget::named_node_group&
bim::axmol::app::bot_game::nodes() const
{
  return m_controls->all_nodes;
}

void bim::axmol::app::bot_game::displaying(
    const bim::game::contest_fingerprint& fingerprint)
{
  m_controls->timer->setString("BIM!");

  m_contest = std::make_unique<bim::game::contest>(
      *m_context.get_game_context(), fingerprint);
  m_controls->arena->prepare(0, fingerprint.player_count, *m_contest);

  m_tick_counter = {};

  m_player_count = fingerprint.player_count;

  for (std::uint8_t i = 0; i != fingerprint.player_count; ++i)
    m_bots[i] = std::make_unique<bim::game::bot>(i, fingerprint.arena_width,
                                                 fingerprint.arena_height,
                                                 fingerprint.seed);
}

void bim::axmol::app::bot_game::displayed()
{
  m_last_tick_date = iscool::time::monotonic_now<std::chrono::nanoseconds>();
  schedule_tick();
}

void bim::axmol::app::bot_game::closing()
{
  stop();
}

void bim::axmol::app::bot_game::schedule_tick()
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

void bim::axmol::app::bot_game::tick()
{
  ZoneScoped;

  const std::chrono::nanoseconds now =
      iscool::time::monotonic_now<std::chrono::nanoseconds>();
  const std::chrono::nanoseconds step = now - m_last_tick_date;

  m_last_tick_date = now;
  schedule_tick();

  bool game_over = false;

  for (int i = 0,
           n = m_tick_counter.add(step, bim::game::contest::tick_interval);
       i != n; ++i)
    {
      const bim::game::contest_result result = m_contest->tick();

      apply_inputs();

      if (!result.still_running())
        {
          game_over = true;
          break;
        }
    }

  refresh_display();

  TracyPlot("Entities",
            (std::int64_t)m_contest->registry().view<entt::entity>().size());

  if (game_over)
    stop();
}

void bim::axmol::app::bot_game::apply_inputs()
{
  for (std::uint8_t i = 0; i != m_player_count; ++i)
    {
      bim::game::player_action* const player_action =
          bim::game::find_player_action_by_index(m_contest->registry(), i);

      if (player_action != nullptr)
        *player_action = m_bots[i]->think(*m_contest);
    }
}

void bim::axmol::app::bot_game::refresh_display()
{
  ZoneScopedC(0x3644a0);

  m_controls->arena->refresh();

  display_main_timer();
}

void bim::axmol::app::bot_game::display_main_timer()
{
  ZoneScoped;

  m_controls->timer->setString(
      bim::app::main_timer_display_string(m_contest->registry()));
}

void bim::axmol::app::bot_game::stop()
{
  m_tick_connection.disconnect();
  m_contest.reset();
}
