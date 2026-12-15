// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/axmol/input/observer/keyboard_gamepad_handle.hpp>
#include <bim/axmol/input/tree.hpp>
#include <bim/axmol/widget/declare_controls_struct.hpp>

#include <bim/game/per_player_array.hpp>

#include <iscool/context.hpp>
#include <iscool/schedule/scoped_connection.hpp>
#include <iscool/signals/declare_signal.hpp>

#include <chrono>
#include <cstdint>
#include <memory>

namespace bim::axmol::widget
{
  class context;
}

namespace bim::game
{
  class contest;
  class contest_result;
  class context;
}

namespace bim::net
{
  class contest_runner;
  struct game_launch_event;
  class game_update_exchange;
  class session_handler;
}

namespace iscool::net
{
  class message_channel;
}

namespace iscool::preferences
{
  class local_preferences;
}

namespace iscool::style
{
  class declaration;
}

namespace iscool::system
{
  class haptic_feedback;
}

namespace bim::axmol::app
{
  class animation_bindings;
  class application_event_dispatcher;

  class online_game
  {
    DECLARE_SIGNAL(void(const bim::game::contest_result&), game_over,
                   m_game_over)

    ic_declare_context(
        m_context,
        ic_context_declare_parent_properties( //
            ((const bim::axmol::app::
                  animation_bindings*)(animation_bindings))                //
            ((const bim::game::context*)(game_context))                    //
            ((const bim::axmol::widget::context*)(widget_context))         //
            ((application_event_dispatcher*)(event_dispatcher))            //
            ((bim::net::session_handler*)(session_handler))                //
            ((iscool::preferences::local_preferences*)(local_preferences)) //
            ((iscool::system::haptic_feedback*)(haptic_feedback))),
        ic_context_no_properties);

  public:
    online_game(const context& context,
                const iscool::style::declaration& style);
    ~online_game();

    bim::axmol::input::node_reference input_node() const;
    const bim::axmol::widget::named_node_group& nodes() const;

    void attached();
    void displaying(const bim::net::game_launch_event& event);
    void displayed();
    void closing();

  private:
    void configure_direction_pad();

    void schedule_tick();
    void tick();

    void apply_inputs();
    void refresh_display();

    void display_main_timer();

    void stop();

  private:
    bim::axmol::input::tree m_inputs;
    bim_declare_controls_struct(controls, m_controls, 7);
    bim::axmol::input::keyboard_gamepad_handle m_keyboard_gamepad;

    const iscool::style::declaration& m_style_pad_on_the_left;
    const iscool::style::declaration& m_style_pad_on_the_right;
    const iscool::style::declaration& m_style_use_joystick;
    const iscool::style::declaration& m_style_use_d_pad;
    const bim::game::per_player_array<const iscool::style::declaration*>
        m_style_player;

    iscool::schedule::scoped_connection m_tick_connection;

    std::chrono::nanoseconds m_last_tick_date;
    std::unique_ptr<bim::game::contest> m_contest;
    std::unique_ptr<iscool::net::message_channel> m_game_channel;
    std::unique_ptr<bim::net::game_update_exchange> m_update_exchange;
    std::unique_ptr<bim::net::contest_runner> m_contest_runner;

    std::uint8_t m_local_player_index;

    bool m_bomb_drop_requested;
    bool m_use_stick;
  };
}
