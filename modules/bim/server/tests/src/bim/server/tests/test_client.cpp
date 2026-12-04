// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/server/tests/test_client.hpp>

#include <bim/server/tests/fake_scheduler.hpp>

#include <bim/net/contest_runner.hpp>
#include <bim/net/exchange/game_launch_event.hpp>
#include <bim/net/exchange/game_update_exchange.hpp>

#include <bim/game/contest.hpp>
#include <bim/game/context/context.hpp>
#include <bim/game/player_action.hpp>

#include <gtest/gtest.h>

bim::server::tests::test_client::test_client(
    bim::server::tests::fake_scheduler& scheduler,
    iscool::net::message_stream& message_stream)
  : m_game_context(new bim::game::context())
  , m_scheduler(scheduler)
  , m_authentication(message_stream)
  , m_new_game(message_stream)
{
  m_authentication.connect_to_authenticated(
      [this](iscool::net::session_id session) -> void
        {
          this->session = session;
        });

  m_authentication.connect_to_error(
      [this](bim::net::authentication_error_code code) -> void
        {
          authentication_error = code;
        });

  m_new_game.connect_to_launch_game(
      [this, &message_stream](const bim::net::game_launch_event& event) -> void
        {
          launch_game(message_stream, event);
        });
}

bim::server::tests::test_client::~test_client() = default;

void bim::server::tests::test_client::authenticate()
{
  authenticate({});
}

void bim::server::tests::test_client::authenticate(std::string_view token)
{
  const bim::net::session_token session_token(token.begin(), token.end());

  session = std::nullopt;
  authentication_error = std::nullopt;

  m_authentication.start(session_token);

  for (int i = 0; (i != 100) && !session; ++i)
    m_scheduler.tick(std::chrono::milliseconds(20));
}

void bim::server::tests::test_client::new_game()
{
  ASSERT_TRUE(!!session);

  m_message_channel.reset();
  m_game_update.reset();
  contest.reset();
  started = std::nullopt;
  players_proposal = std::nullopt;

  m_game_proposal_connection = m_new_game.connect_to_game_proposal(
      [this](std::span<const bim::net::user_id> players) -> void
        {
          players_proposal =
              std::vector<bim::net::user_id>(players.begin(), players.end());
        });

  m_new_game.start(*session, {});
}

void bim::server::tests::test_client::new_game_auto_accept()
{
  new_game_auto_accept({});
}

void bim::server::tests::test_client::new_game_auto_accept(
    bim::game::feature_flags f)
{
  ASSERT_TRUE(!!session);

  m_message_channel.reset();
  m_game_update.reset();
  contest.reset();
  started = std::nullopt;
  players_proposal = std::nullopt;

  m_game_proposal_connection = m_new_game.connect_to_game_proposal(
      [this](std::span<const bim::net::user_id> players) -> void
        {
          if (players.size() <= 1)
            return;

          players_proposal =
              std::vector<bim::net::user_id>(players.begin(), players.end());
          accept_game();
        });

  m_new_game.start(*session, f);
}

void bim::server::tests::test_client::new_game_auto_accept(
    const bim::net::game_name& name)
{
  ASSERT_TRUE(!!session);

  m_message_channel.reset();
  m_game_update.reset();
  contest.reset();
  started = std::nullopt;
  players_proposal = std::nullopt;

  m_game_proposal_connection = m_new_game.connect_to_game_proposal(
      [this](std::span<const bim::net::user_id> players) -> void
        {
          if (players.size() <= 1)
            return;

          players_proposal =
              std::vector<bim::net::user_id>(players.begin(), players.end());
          accept_game();
        });

  m_new_game.start(*session, {}, name);
}

void bim::server::tests::test_client::accept_game()
{
  m_game_proposal_connection.disconnect();
  result = bim::game::contest_result::create_still_running();
  m_new_game.accept();
}

void bim::server::tests::test_client::tick(std::chrono::nanoseconds d)
{
  ASSERT_NE(nullptr, contest_runner);
  result = contest_runner->run(d);
}

bool bim::server::tests::test_client::is_in_game() const
{
  return !!started && *started;
}

void bim::server::tests::test_client::leave_game()
{
  started = std::nullopt;
  m_game_update.reset();
}

void bim::server::tests::test_client::set_action(
    const bim::game::player_action& action)
{
  bim::game::player_action* const p = bim::game::find_player_action_by_index(
      contest->registry(), player_index);

  ASSERT_NE(nullptr, p) << "player_index=" << player_index;

  *p = action;
}

void bim::server::tests::test_client::launch_game(
    iscool::net::message_stream& stream,
    const bim::net::game_launch_event& event)
{
  EXPECT_TRUE(!!session);

  player_index = event.player_index;
  game_launch_event = event;

  m_message_channel = std::make_unique<iscool::net::message_channel>(
      stream, *session, event.channel);
  m_game_update = std::make_unique<bim::net::game_update_exchange>(
      *m_message_channel, event.fingerprint.player_count);
  contest =
      std::make_unique<bim::game::contest>(*m_game_context, event.fingerprint);
  contest_runner = std::make_unique<bim::net::contest_runner>(
      *contest, *m_game_update, event.player_index,
      event.fingerprint.player_count);

  m_game_update->connect_to_started(
      [this]() -> void
        {
          started.emplace(true);
        });

  m_game_update->start();
}
