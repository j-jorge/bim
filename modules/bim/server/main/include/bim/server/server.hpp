// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <bim/server/service/authentication_service.hpp>
#include <bim/server/service/business_registration_service.hpp>
#include <bim/server/service/game_service.hpp>
#include <bim/server/service/lobby_service.hpp>
#include <bim/server/service/matchmaking_service.hpp>
#include <bim/server/service/session_service.hpp>
#include <bim/server/service/statistics_service.hpp>

#include <bim/business/request_headers.hpp>

#include <iscool/net/socket_stream.hpp>

namespace bim::server
{
  struct config;

  class server
  {
  public:
    explicit server(const config& config);

    [[nodiscard]] unsigned short port() const;

    void shut_down();
    [[nodiscard]] bool has_any_activity() const;

  private:
    void dispatch(const iscool::net::endpoint& endpoint,
                  const iscool::net::message& message);

  private:
    iscool::net::socket_stream m_socket;

    bim::business::request_headers m_request_headers;
    business_registration_service m_business_registration;
    statistics_service m_statistics;
    session_service m_session_service;
    authentication_service m_authentication_service;
    game_service m_game_service;
    lobby_service m_lobby_service;
  };
}
