// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/server/server.hpp>

#include <bim/server/config.hpp>

#include <bim/net/message/protocol_version.hpp>

#include <iscool/log/log.hpp>
#include <iscool/log/nature/info.hpp>
#include <iscool/net/message/message.hpp>

bim::server::server::server(const config& config)
  : m_socket(config.port)
  , m_request_headers(config.business_token)
  , m_business_registration(config, m_request_headers, port())
  , m_statistics(config)
  , m_session_service(config, m_statistics)
  , m_authentication_service(config, m_socket, m_session_service, m_statistics)
  , m_game_service(config, m_socket, m_session_service, m_statistics)
  , m_lobby_service(config, m_socket, m_session_service, m_game_service)
{
  ic_log(iscool::log::nature::info(), "server", "Server is up on port {}.",
         port());
  ic_log(iscool::log::nature::info(), "server", "Protocol version is {}.",
         bim::net::protocol_version);

  m_authentication_service.connect_to_message(
      [this](const iscool::net::endpoint& endpoint,
             const iscool::net::message& message)
        {
          dispatch(endpoint, message);
        });
}

unsigned short bim::server::server::port() const
{
  return m_socket.local_port();
}

void bim::server::server::shut_down()
{
  m_authentication_service.shut_down();
  m_lobby_service.shut_down();
}

bool bim::server::server::has_any_activity() const
{
  return m_game_service.has_active_games();
}

void bim::server::server::dispatch(const iscool::net::endpoint& endpoint,
                                   const iscool::net::message& message)
{
  // The message comes from an active session, we can process it.
  if (message.get_channel_id() == 0)
    m_lobby_service.process(endpoint, message);
  else
    m_game_service.process(endpoint, message);
}
