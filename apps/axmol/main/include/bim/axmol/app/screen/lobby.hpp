// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/axmol/app/shop_intent_fwd.hpp>

#include <bim/axmol/input/observer/tap_observer_handle.hpp>
#include <bim/axmol/input/tree.hpp>
#include <bim/axmol/widget/declare_controls_struct.hpp>

#include <iscool/context.hpp>
#include <iscool/signals/declare_signal.hpp>
#include <iscool/signals/scoped_connection.hpp>

namespace bim::axmol::widget
{
  class context;
}

namespace bim::business
{
  class request_headers;
}

namespace bim::game
{
  struct contest_fingerprint;
}

namespace bim::net
{
  class hello_exchange;
  class hello_ok;
  class session_handler;
}

namespace bim::app
{
  class analytics_service;
  class player_profile;
  class user_profile_cache;
  struct config;
}

namespace iscool::audio
{
  class mixer;
}

namespace iscool::preferences
{
  class local_preferences;
}

namespace iscool::social
{
  class service;
}

namespace iscool::style
{
  class declaration;
}

namespace iscool::system
{
  class haptic_feedback;
}

namespace ax
{
  class Label;
}

namespace bim::axmol::app
{
  class application_event_dispatcher;
  class debug_popup;
  class feature_deck;
  class main_scene;
  class message_popup;
  class nickname_editor_popup;
  class player_statistics_popup;
  class settings_popup;
  class wallet;

  class lobby
  {
    DECLARE_VOID_SIGNAL(play, m_play)
    DECLARE_SIGNAL(void(const bim::game::contest_fingerprint&), bot_game,
                   m_bot_game)
    DECLARE_VOID_SIGNAL(game_features, m_game_features)
    DECLARE_SIGNAL(void(shop_intent), shop, m_shop)
    DECLARE_VOID_SIGNAL(reset, m_reset)

    ic_declare_context(
        m_context,
        ic_context_declare_parent_properties(                              //
            ((const bim::business::request_headers*)(request_headers))     //
            ((bim::app::player_profile*)(player_profile))                  //
            ((bim::app::user_profile_cache*)(profile_cache))               //
            ((const bim::app::config*)(config))                            //
            ((const bim::axmol::widget::context*)(widget_context))         //
            ((main_scene*)(main_scene))                                    //
            ((bim::app::analytics_service*)(analytics))                    //
            ((application_event_dispatcher*)(event_dispatcher))            //
            ((bim::net::session_handler*)(session_handler))                //
            ((iscool::audio::mixer*)(audio))                               //
            ((iscool::preferences::local_preferences*)(local_preferences)) //
            ((iscool::social::service*)(social))                           //
            ((iscool::system::haptic_feedback*)(haptic_feedback))          //
            ((bool)(enable_debug))                                         //
            ((const std::string&)(device_id))                              //
            ),
        ic_context_no_properties);

  public:
    lobby(const context& context, const iscool::style::declaration& style);
    ~lobby();

    bim::axmol::input::node_reference input_node() const;
    const bim::axmol::widget::named_node_group& nodes() const;

    void attached();
    void displaying();
    void displayed();
    void closing();

  private:
    void update_server_stats(const bim::net::hello_ok& message);

    void apply_connected_state();

    void increment_debug_activator_counter();
    void enable_debug();
    void show_debug();

    void show_settings();
    void play_online();

    void open_shop_from_wallet();
    void open_shop_from_button();

    void open_game_features() const;
    void open_player_stats() const;

    void open_nickname_editor() const;

  private:
    bim::axmol::input::tree m_inputs;
    bim_declare_controls_struct(controls, m_controls, 8);
    ax::Label& m_server_statistics_label;
    ax::Label& m_player_name_label;
    feature_deck& m_feature_deck;

    const std::unique_ptr<bim::net::hello_exchange> m_hello_exchange;

    const std::unique_ptr<wallet> m_wallet;

    std::unique_ptr<settings_popup> m_settings;
    std::unique_ptr<player_statistics_popup> m_player_statistics;
    std::unique_ptr<nickname_editor_popup> m_nickname_editor;
    std::unique_ptr<message_popup> m_message;
    std::unique_ptr<debug_popup> m_debug;

    iscool::signals::scoped_connection m_session_connection;

    bim::axmol::input::tap_observer_handle m_debug_tap;
    std::uint8_t m_debug_activator_counter;

    bim::axmol::widget::named_node_group m_all_nodes;
  };
}
