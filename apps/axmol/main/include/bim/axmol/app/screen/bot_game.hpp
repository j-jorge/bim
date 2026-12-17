// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/axmol/input/observer/single_key_observer_handle.hpp>
#include <bim/axmol/input/tree.hpp>
#include <bim/axmol/widget/declare_controls_struct.hpp>

#include <bim/game/per_player_array.hpp>
#include <bim/game/tick_counter.hpp>

#include <iscool/context.hpp>
#include <iscool/schedule/scoped_connection.hpp>
#include <iscool/signals/declare_signal.hpp>

#include <chrono>

namespace bim::axmol::widget
{
  class context;
}

namespace bim::game
{
  class bot;
  class contest;
  class context;
  struct contest_fingerprint;
}

namespace iscool::style
{
  class declaration;
}

namespace bim::axmol::app
{
  class animation_bindings;
  class application_event_dispatcher;

  class bot_game
  {
    DECLARE_SIGNAL(void(), back, m_back)

    ic_declare_context(
        m_context,
        ic_context_declare_parent_properties(                      //
            ((const bim::game::context*)(game_context))            //
            ((const bim::axmol::widget::context*)(widget_context)) //
            ),
        ic_context_no_properties);

  public:
    bot_game(const context& context, const iscool::style::declaration& style);
    ~bot_game();

    bim::axmol::input::node_reference input_node() const;
    const bim::axmol::widget::named_node_group& nodes() const;

    void displaying(const bim::game::contest_fingerprint& fingerprint);
    void displayed();
    void closing();

  private:
    void schedule_tick();
    void tick();

    void apply_inputs();
    void refresh_display();

    void display_main_timer();

    void stop();

  private:
    bim::axmol::input::single_key_observer_handle m_escape;
    bim::axmol::input::tree m_inputs;
    bim_declare_controls_struct(controls, m_controls, 3);

    iscool::schedule::scoped_connection m_tick_connection;

    std::chrono::nanoseconds m_last_tick_date;
    std::unique_ptr<bim::game::contest> m_contest;
    bim::game::tick_counter m_tick_counter;

    bim::game::per_player_array<std::unique_ptr<bim::game::bot>> m_bots;

    std::uint8_t m_player_count;
  };
}
