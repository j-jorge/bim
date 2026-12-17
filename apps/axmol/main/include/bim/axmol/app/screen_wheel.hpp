// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/axmol/app/shop_intent_fwd.hpp>

#include <bim/axmol/input/tree.hpp>
#include <bim/axmol/widget/declare_controls_struct.hpp>

#include <bim/table_2d.hpp>

#include <iscool/context.hpp>
#include <iscool/signals/declare_signal.hpp>
#include <iscool/signals/scoped_connection.hpp>

#include <axmol/math/Vec2.h>

#include <boost/container/flat_map.hpp>

#include <memory>
#include <string>

namespace bim
{
  namespace axmol::widget
  {
    class context;
  }

  namespace app
  {
    struct config;
    class player_profile;
    class user_profile_cache;
  }

  namespace business
  {
    class request_headers;
  }

  namespace net
  {
    class keep_alive_exchange;
    class session_handler;
    struct game_launch_event;
  }

  namespace game
  {
    class contest_result;
    class context;
    struct contest_fingerprint;
  }
}

namespace iscool
{
  namespace audio
  {
    class mixer;
  }

  namespace preferences
  {
    class local_preferences;
  }

  namespace social
  {
    class service;
  }

  namespace style
  {
    class declaration;
  }

  namespace system
  {
    class haptic_feedback;
  }
}

namespace bim::app
{
  class analytics_service;
}

namespace bim::axmol::app
{
  class animation_bindings;
  class application_event_dispatcher;
  class bot_game;
  class end_game;
  class game_features;
  class lobby;
  class main_scene;
  class matchmaking;
  class message_popup;
  class online_game;
  class scene_lock;
  class shop;

  class screen_wheel
  {
    DECLARE_VOID_SIGNAL(reset, m_reset)

    ic_declare_context(
        m_context,
        ic_context_declare_parent_properties( //
            ((const bim::axmol::app::
                  animation_bindings*)(animation_bindings))                //
            ((const bim::game::context*)(game_context))                    //
            ((iscool::preferences::local_preferences*)(local_preferences)) //
            ((const bim::business::request_headers*)(request_headers))     //
            ((bim::app::player_profile*)(player_profile))                  //
            ((bim::app::user_profile_cache*)(profile_cache))               //
            ((const bim::axmol::widget::context*)(widget_context))         //
            ((main_scene*)(main_scene))                                    //
            ((bim::app::analytics_service*)(analytics))                    //
            ((application_event_dispatcher*)(event_dispatcher))            //
            ((const bim::app::config*)(config))                            //
            ((bim::net::session_handler*)(session_handler))                //
            ((iscool::audio::mixer*)(audio))                               //
            ((iscool::social::service*)(social))                           //
            ((iscool::system::haptic_feedback*)(haptic_feedback))          //
            ((bool)(enable_debug))                                         //
            ((const std::string&)(device_id))                              //
            ),
        ic_context_no_properties);

  public:
    screen_wheel(const context& context,
                 const iscool::style::declaration& style);
    ~screen_wheel();

  private:
    void map_nodes(ax::Node& container,
                   const bim::axmol::widget::named_node_group& nodes,
                   const iscool::style::declaration& style,
                   const std::string& bounds_style_name) const;

    void wire_permanent_connections();
    void connect_keep_alive();

    void configure_screen_transitions();

    void switch_view(ax::Node& new_view);

    void animate_lobby_to_matchmaking();
    void animate_matchmaking_to_game(const bim::net::game_launch_event& event);
    void animate_matchmaking_to_lobby();

    void animate_lobby_to_bot_game(
        const bim::game::contest_fingerprint& fingerprint);
    void animate_bot_game_to_lobby();

    void animate_game_to_end_game(const bim::game::contest_result& result);
    void animate_end_game_to_lobby();
    void animate_end_game_to_matchmaking();

    void animate_lobby_to_shop(shop_intent intent);
    void animate_shop_to_lobby();
    void animate_shop_to_game_features();

    void animate_lobby_to_game_features();
    void animate_game_features_to_lobby();
    void animate_game_features_to_shop(shop_intent intent);

    void display_lobby();
    void lobby_displayed();

    void display_matchmaking();
    void matchmaking_displayed();

    void display_bot_game(const bim::game::contest_fingerprint& fingerprint);
    void bot_game_displayed();

    void display_online_game(const bim::net::game_launch_event& event);
    void online_game_displayed();

    void display_end_game(const bim::game::contest_result& result);
    void end_game_displayed();

    void display_shop();
    void shop_displayed();

    void display_game_features();
    void game_features_displayed();

    void disconnected();

    bool can_open_shop(shop_intent intent);

  private:
    using leave_shop_f = void (screen_wheel::*)();

  private:
    bim::axmol::ref_ptr<ax::Node> m_main_container;
    bim::axmol::input::tree m_inputs;
    ax::Node* m_active_view;

    bim_declare_controls_struct(controls, m_controls, 7);

    std::unique_ptr<lobby> m_lobby;
    std::unique_ptr<matchmaking> m_matchmaking;
    std::unique_ptr<bot_game> m_bot_game;
    std::unique_ptr<online_game> m_online_game;
    std::unique_ptr<end_game> m_end_game;
    std::unique_ptr<game_features> m_game_features;
    std::unique_ptr<shop> m_shop;

    boost::container::flat_map<const ax::Node*, std::uint8_t> m_screen_index;
    bim::table_2d<ax::Vec2> m_screen_to_screen_direction;
    boost::container::flat_map<std::uint8_t, void (screen_wheel::*)()>
        m_displayed;

    std::unique_ptr<message_popup> m_message_popup;
    std::unique_ptr<message_popup> m_yes_no_popup;
    iscool::signals::scoped_connection m_message_connection;

    std::unique_ptr<bim::net::keep_alive_exchange> m_keep_alive;
    iscool::signals::scoped_connection m_keep_alive_connection;
    iscool::signals::scoped_connection m_session_handler_connection;

    leave_shop_f m_leave_shop;

    bool m_silently_reconnect;
  };
}
