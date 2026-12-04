#include <fas/testing.hpp>
#include <btpclient/btpsharding.hpp>
#include <btpclient/btpsharding_options.hpp>
#include <string>
#include <vector>

namespace {

using namespace wamba::btp;

typedef std::vector<std::string> messages_t;

// Возвращает содержимое "data":[...] для метрики с заданным именем или "<none>"
std::string metric_data(const messages_t& msgs, const std::string& name)
{
  const std::string key = "\"name\":\"" + name + "\"";
  for ( const auto& m : msgs )
  {
    auto p = m.find(key);
    if ( p == std::string::npos )
      continue;
    auto d = m.find("\"data\":[", p);
    if ( d == std::string::npos )
      continue;
    d += 8;
    auto e = m.find(']', d);
    return m.substr(d, e - d);
  }
  return "<none>";
}

btpshard_options make_shard(messages_t* times, messages_t* sizes)
{
  btpshard_options so;
  so.only_pack = true;
  so.time_client.udp.addr = "0.0.0.0";
  so.time_client.udp.port = "38000";
  so.size_client.udp.addr = "0.0.0.0";
  so.size_client.udp.port = "38001";
  if ( times )
    so.time_client.udp.test = [times](data_ptr d){ times->push_back(std::string(d->begin(), d->end())); };
  if ( sizes )
    so.size_client.udp.test = [sizes](data_ptr d){ sizes->push_back(std::string(d->begin(), d->end())); };
  return so;
}

UNIT(release_without_shards, "Нет активных шардов: release_meter не должен падать")
{
  using namespace fas::testing;

  {
    btpsharding_options opt;
    btpsharding cli(opt);
    wrtstat::id_t id = cli.create_meter(1, 100);
    t << is_true<expect>( id != wrtstat::bad_id ) << FAS_FL;
    // раньше: деление на ноль (SIGFPE)
    t << is_false<expect>( cli.release_meter(id, 10) ) << FAS_FL;
    t << is_false<expect>( cli.release_meter(wrtstat::bad_id, 10) ) << FAS_FL;
    t << is_false<expect>( cli.release_meter(0, 10) ) << FAS_FL;
  }

  {
    btpsharding_options opt;
    btpshard_options so;
    so.shard_weight = 0;
    opt.shards.push_back(so);
    btpsharding cli(opt);
    wrtstat::id_t id = cli.create_meter("s", "svc", "srv", "op", 1, 100);
    t << is_false<expect>( cli.release_meter(id, 10) ) << FAS_FL;
    t << is_false<expect>( cli.release_meter(wrtstat::bad_id, 10) ) << FAS_FL;
  }
}

UNIT(release_complex_sizes, "release_meter(id, script, ...): :write — размер запроса, :read — размер ответа")
{
  using namespace fas::testing;

  messages_t times, sizes;
  btpsharding_options opt;
  opt.shards.push_back( make_shard(&times, &sizes) );
  btpsharding cli(opt);

  wrtstat::id_t id = cli.create_meter(1, 100);
  t << is_true<expect>( id != wrtstat::bad_id ) << FAS_FL;
  t << is_true<expect>( cli.release_meter(id, "", "svc", "srv", "op", 200) ) << FAS_FL;
  cli.pushout();

  t << equal<expect, std::string>( metric_data(sizes, "service~~svc~~srv~~op:write"), "100" ) << FAS_FL;
  t << equal<expect, std::string>( metric_data(sizes, "service~~svc~~srv~~op:read"), "200" ) << FAS_FL;
  t << is_true<expect>( metric_data(times, "service~~svc~~srv~~op") != "<none>" ) << FAS_FL;
}

UNIT(release_named_sizes, "Именованный счётчик в режиме only_pack тоже отправляет размеры")
{
  using namespace fas::testing;

  messages_t times, sizes;
  btpsharding_options opt;
  opt.shards.push_back( make_shard(&times, &sizes) );
  btpsharding cli(opt);

  wrtstat::id_t id = cli.create_meter("", "svc", "srv", "op", 1, 100);
  t << is_true<expect>( id != wrtstat::bad_id ) << FAS_FL;
  t << is_true<expect>( cli.release_meter(id, 200) ) << FAS_FL;
  cli.pushout();

  t << equal<expect, std::string>( metric_data(sizes, "service~~svc~~srv~~op:write"), "100" ) << FAS_FL;
  t << equal<expect, std::string>( metric_data(sizes, "service~~svc~~srv~~op:read"), "200" ) << FAS_FL;
  t << is_true<expect>( metric_data(times, "service~~svc~~srv~~op") != "<none>" ) << FAS_FL;
}

UNIT(shard_features, "shard_features определяет, из каких частей имени считается шард")
{
  using namespace fas::testing;

  auto run = [&](int features, size_t& hits0, size_t& hits1)
  {
    messages_t times0, times1;
    btpsharding_options opt;
    opt.shard_features = features;
    opt.shards.push_back( make_shard(&times0, nullptr) );
    opt.shards.push_back( make_shard(&times1, nullptr) );
    btpsharding cli(opt);
    for ( int i = 0; i < 200; ++i )
      cli.add_time("script", "svc" + std::to_string(i), "srv", "op" + std::to_string(i), 1, 1);
    cli.pushout();
    hits0 = times0.size();
    hits1 = times1.size();
  };

  size_t h0 = 0, h1 = 0;

  // Только script: все метрики одного скрипта обязаны попасть в один шард
  run( int(shard_feature::script), h0, h1 );
  t << is_true<expect>( (h0 == 0) != (h1 == 0) ) << FAS_FL;
  t << message("script only: ") << h0 << " / " << h1;

  // Все признаки: метрики распределяются по обоим шардам
  run( int(shard_feature::all), h0, h1 );
  t << is_true<expect>( h0 != 0 && h1 != 0 ) << FAS_FL;
  t << message("all: ") << h0 << " / " << h1;
}

}// namespace

BEGIN_SUITE(sharding, "")
  ADD_UNIT(release_without_shards)
  ADD_UNIT(release_complex_sizes)
  ADD_UNIT(release_named_sizes)
  ADD_UNIT(shard_features)
END_SUITE(sharding)
