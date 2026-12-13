// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/app/business/player_profile.hpp>
#include <bim/app/config.hpp>
#include <bim/app/job/authenticate_with_business_job.hpp>
#include <bim/app/job/fetch_config_job.hpp>

#include <bim/axmol/widget/animation/animation_cache.hpp>

#include <bim/business/request_headers.hpp>

#include <bim/net/session_handler.hpp>

#include <bim/game/context/context.hpp>

#include <iscool/context.hpp>
#include <iscool/http/request_connection.hpp>
#include <iscool/signals/declare_signal.hpp>
#include <iscool/signals/scoped_connection.hpp>
#include <iscool/style/declaration.hpp>

#include <cstdint>
#include <memory>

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

  namespace system
  {
    class haptic_feedback;
  }
}

namespace bim::net
{
  enum class authentication_error_code : std::uint8_t;
}

namespace bim::axmol::widget
{
  class context;
}

namespace bim::app
{
  class analytics_service;
  class fetch_player_profile_job;
  class push_legacy_state_job;
  class user_profile_cache;
  struct legacy_state_transfer_response;
}

namespace Json
{
  class Value;
}

namespace bim::axmol::app
{
  class animation_bindings;
  class application_event_dispatcher;
  class loading_screen;
  class main_scene;
  class message_popup;
  class screen_wheel;

  class main_task
  {
    DECLARE_VOID_SIGNAL(reset, m_reset)

    ic_declare_context(
        m_context,
        ic_context_declare_parent_properties(                              //
            ((bim::axmol::widget::context*)(widget_context))               //
            ((main_scene*)(main_scene))                                    //
            ((bim::app::analytics_service*)(analytics))                    //
            ((application_event_dispatcher*)(event_dispatcher))            //
            ((iscool::audio::mixer*)(audio))                               //
            ((iscool::preferences::local_preferences*)(local_preferences)) //
            ((iscool::social::service*)(social))                           //
            ((iscool::system::haptic_feedback*)(haptic_feedback))          //
            ((bool)(enable_debug))                                         //
            ),
        ic_context_declare_properties(                  //
            ((const bim::game::context*)(game_context)) //
            ((const bim::axmol::app::
                  animation_bindings*)(animation_bindings))            //
            ((bim::axmol::widget::animation_cache*)(animation_cache))  //
            ((bim::net::session_handler*)(session_handler))            //
            ((bim::app::config*)(config))                              //
            ((const bim::business::request_headers*)(request_headers)) //
            ((bim::app::player_profile*)(player_profile))              //
            ((bim::app::user_profile_cache*)(profile_cache))           //
            ((const std::string&)(device_id))                          //
            ));

  public:
    main_task(context context, const iscool::style::declaration& style);
    ~main_task();

    void start();

  private:
    struct steps;

  private:
    void resources_loaded();

    void try_create_minimal_ui();
    void create_minimal_ui();
    void create_main_ui();

    void config_ready();

    void display_version_update_message();

    void business_server_connection_success(std::string session_token);
    void business_server_connection_error(int status);

    void try_connect_to_game_server();
    void connect_to_game_server();
    void game_server_connection_error(
        bim::net::authentication_error_code error_code);

    void start_authenticated_jobs();

    void try_open();

    void queue_message(std::string message);
    void try_show_message();

  private:
    const std::string m_device_id;

    iscool::style::declaration m_style;
    std::unique_ptr<loading_screen> m_loading_screen;

    bim::net::session_handler m_session_handler;
    std::unique_ptr<message_popup> m_message_popup;
    std::unique_ptr<bim::app::user_profile_cache> m_profiles;
    std::unique_ptr<screen_wheel> m_screen_wheel;

    iscool::signals::scoped_connection m_loader_connection;
    iscool::signals::scoped_connection
        m_session_authentication_error_connection;
    iscool::signals::scoped_connection m_message_connection;

    bim::app::fetch_config_job m_fetch_config;
    bim::app::authenticate_with_business_job m_authenticate_with_business;

    std::unique_ptr<bim::app::push_legacy_state_job> m_push_legacy_state;
    std::unique_ptr<bim::app::fetch_player_profile_job> m_fetch_player_profile;

    bim::business::request_headers m_request_headers;

    bim::app::config m_config;
    std::string m_session_token;
    bim::app::player_profile m_player_profile;

    std::uint8_t m_done_steps;

    /// Pending messages to be shown to the user.
    std::vector<std::string> m_messages;

    const bim::game::context m_game_context;
    bim::axmol::widget::animation_cache m_animation_cache;
    std::unique_ptr<const animation_bindings> m_animation_bindings;
  };
}
