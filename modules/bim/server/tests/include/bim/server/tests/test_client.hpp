// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/net/exchange/authentication_exchange.hpp>
#include <bim/net/exchange/game_launch_event.hpp>
#include <bim/net/exchange/new_game_exchange.hpp>
#include <bim/net/message/game_name.hpp>
#include <bim/net/message/user_id.hpp>

#include <bim/game/contest_result.hpp>
#include <bim/game/feature_flags_fwd.hpp>

#include <iscool/net/message/session_id.hpp>
#include <iscool/signals/connection.hpp>

#include <chrono>
#include <memory>
#include <optional>
#include <string_view>

namespace iscool::net
{
  class message_channel;
}

namespace bim
{
  namespace game
  {
    class contest;
    class context;
    struct player_action;
  }

  namespace net
  {
    class contest_runner;
    class game_update_exchange;
  }
}

namespace bim::server::tests
{
  class fake_scheduler;

  class test_client
  {
  public:
    test_client(bim::server::tests::fake_scheduler& scheduler,
                iscool::net::message_stream& message_stream);
    ~test_client();

    void authenticate();
    void authenticate(std::string_view token);
    void new_game();
    void new_game_auto_accept();
    void new_game_auto_accept(bim::game::feature_flags f);
    void new_game_auto_accept(const bim::net::game_name& name);
    void accept_game();
    void tick(std::chrono::nanoseconds d);

    bool is_in_game() const;
    void leave_game();

    void set_action(const bim::game::player_action& action);

  private:
    const std::unique_ptr<const bim::game::context> m_game_context;

  public:
    std::optional<iscool::net::session_id> session;
    std::optional<bim::net::authentication_error_code> authentication_error;

    std::optional<std::vector<bim::net::user_id>> players_proposal;
    std::optional<bim::net::game_launch_event> game_launch_event;
    std::optional<bool> started;
    std::unique_ptr<bim::net::contest_runner> contest_runner;
    std::unique_ptr<bim::game::contest> contest;
    bim::game::contest_result result;
    int player_index;
    bim::net::user_id user_id;

  private:
    void launch_game(iscool::net::message_stream& stream,
                     const bim::net::game_launch_event& event);

  private:
    bim::server::tests::fake_scheduler& m_scheduler;

    bim::net::authentication_exchange m_authentication;
    bim::net::new_game_exchange m_new_game;
    iscool::signals::connection m_game_proposal_connection;
    std::unique_ptr<iscool::net::message_channel> m_message_channel;

    std::unique_ptr<bim::net::game_update_exchange> m_game_update;
  };
}
