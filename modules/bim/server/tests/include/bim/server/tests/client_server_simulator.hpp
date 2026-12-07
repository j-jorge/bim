// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/server/tests/fake_scheduler.hpp>
#include <bim/server/tests/test_client.hpp>

#include <bim/server/server.hpp>

#include <iscool/log/setup.hpp>
#include <iscool/net/message_channel.hpp>

#include <array>
#include <functional>

namespace bim::server::tests
{
  class client_server_simulator
  {
  public:
    client_server_simulator(std::uint8_t player_count,
                            const bim::server::config& config);
    ~client_server_simulator();

    void authenticate();
    void authenticate_with_business_token();
    void join_game();
    void tick();
    void tick(std::chrono::nanoseconds d);
    void tick(std::size_t tick_count);
    void tick(int client_index, std::size_t tick_count);
    void wait(std::chrono::milliseconds d);
    void wait(const std::function<bool()>& ready);
    void wait(const std::function<bool()>& ready,
              std::chrono::milliseconds tick_delay);

    void drop_bombs(std::uint8_t client_index_mask);
    void wait_game_over();

  private:
    const std::uint8_t m_player_count;

    iscool::log::scoped_initializer m_log;
    bim::server::tests::fake_scheduler m_scheduler;

  public:
    bim::server::server server;

  private:
    iscool::net::socket_stream m_socket_stream;

  public:
    iscool::net::message_stream message_stream;
    const bim::server::config config;
    std::array<bim::server::tests::test_client, 4> clients;
  };
}
