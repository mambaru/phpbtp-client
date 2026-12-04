#include "tcpclient.hpp"
#include "../logger.hpp"
#include <fas/system/memory.hpp>
#include <iostream>

namespace wamba{ namespace btp{

using boost::asio::ip::tcp;

tcpclient::tcpclient(context_type& ct)
  : _context(ct)
  , _socket(ct)
{
}

bool tcpclient::connect(const tcpclient_options& opt)
try
{
  _suspend = opt.suspend;

  _test = opt.test;
  tcp::resolver resolver(_context);

  if ( !opt.addr.empty() && !opt.port.empty() )
  {
    _receiver_endpoint = *resolver.resolve(tcp::v4(), opt.addr, opt.port).begin();
  }
  else
  {
    _suspend = true;
  }

  if ( !_suspend )
    return this->reconnect_();
  return true;
}
catch(const boost::system::error_code& ec)
{
  BTP_LOG_ERROR("tcpclient::connect: " << ec.message())
  _suspend = true;
  return false;
}
catch(const std::exception& ec)
{
  BTP_LOG_ERROR("tcpclient::connect: " << ec.what())
  _suspend = true;
  return false;
}
catch(...)
{
  BTP_LOG_ERROR("tcpclient::connect: ... (unknown)" )
  _suspend = true;
  return false;
}

bool tcpclient::send(const data_ptr& d, const handler_fun& handler)
try
{
  if ( _suspend )
    return true;

  BTP_LOG_DEBUG("tcpclient::send")

  if (_test!=nullptr)
  {
    BTP_LOG_DEBUG("tcpclient::send TEST!")
    _test( std::make_unique<data_type>(d->begin(), d->end() ) );
    return true;
  }

  BTP_LOG_DEBUG("tcpclient::send to ")

  // Peer close (e.g. btpd restart) is not reported by the first write after it,
  // so the stale connection has to be detected before sending.
  if ( !this->is_alive_() && !this->reconnect_() )
    return false;

  if ( !this->write_(d) )
  {
    if ( !this->reconnect_() || !this->write_(d) )
    {
      this->close_();
      return false;
    }
  }

  if ( handler != nullptr )
  {
    auto res = std::make_unique<data_type>();
    res->resize(65535);
    boost::system::error_code ec;
    size_t bytes_transferred =
      _socket.receive(boost::asio::buffer(res->data(),res->size()), 0, ec);
    if ( ec )
    {
      BTP_LOG_ERROR("tcpclient::send receive: " << ec.message())
      this->close_();
      return false;
    }
    res->resize(bytes_transferred);
    handler( std::move(res) );
  }
  return true;
}
catch(const boost::system::error_code& ec)
{
  BTP_LOG_ERROR("tcpclient::send: " << ec.message())
  this->close_();
  return false;
}
catch(const std::exception& ec)
{
  BTP_LOG_ERROR("tcpclient::send: " << ec.what())
  this->close_();
  return false;
}
catch(...)
{
  BTP_LOG_ERROR("tcpclient::send: ... (unknown)" )
  this->close_();
  return false;
}

bool tcpclient::is_suspend()
{
  return _suspend;
}

bool tcpclient::reconnect_()
{
  this->close_();
  boost::system::error_code ec;
  _socket.open(tcp::v4(), ec);
  if ( !ec )
    _socket.connect(_receiver_endpoint, ec);
  if ( ec )
  {
    BTP_LOG_ERROR("tcpclient::reconnect: " << _receiver_endpoint << " " << ec.message())
    this->close_();
    return false;
  }
  BTP_LOG_MESSAGE("tcpclient::reconnect: connected to " << _receiver_endpoint)
  return true;
}

bool tcpclient::is_alive_()
{
  if ( !_socket.is_open() )
    return false;

  boost::system::error_code ec;
  _socket.non_blocking(true, ec);
  if ( ec )
    return false;

  char ch = 0;
  size_t bytes = _socket.receive(boost::asio::buffer(&ch, 1), tcp::socket::message_peek, ec);
  boost::system::error_code ignored;
  _socket.non_blocking(false, ignored);

  if ( ec == boost::asio::error::would_block )
    return true;
  if ( ec )
  {
    BTP_LOG_WARNING("tcpclient: connection to " << _receiver_endpoint << " lost: " << ec.message())
    return false;
  }
  return bytes > 0;
}

void tcpclient::close_()
{
  boost::system::error_code ignored;
  if ( _socket.is_open() )
    _socket.close(ignored);
}

bool tcpclient::write_(const data_ptr& d)
{
  boost::system::error_code ec;
  boost::asio::write(_socket, boost::asio::buffer(d->data(),d->size()), ec);
  if ( ec )
  {
    BTP_LOG_ERROR("tcpclient::send: " << ec.message())
    return false;
  }
  return true;
}

}}
