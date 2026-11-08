#include <plainroot/graph/graph.hpp>
#include <plainroot/graph_lua/graph_lua.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <unistd.h>

#ifndef PLAINROOT_GRAPH_LUA_SOURCE_DIR
#define PLAINROOT_GRAPH_LUA_SOURCE_DIR "."
#endif

namespace {

using namespace std::chrono_literals;
using plainroot::graph::CartesianTransform;
using plainroot::graph::Geometry;
using plainroot::graph::Layer;
using plainroot::graph::Scale;
using plainroot::graph::ScaleType;

bool fail(const char *message) {
  std::fprintf(stderr, "graph-lua contract: %s\n", message);
  return false;
}

std::filesystem::path example(const char *name) {
  return std::filesystem::path(PLAINROOT_GRAPH_LUA_SOURCE_DIR) / "examples" /
         name;
}

bool read_layer(const plainroot::graph_lua::Document &document,
                std::size_t index, plainroot_graph_lua_layer_v1 *layer) {
  layer->struct_size = sizeof(*layer);
  return document.layer(index, layer);
}

bool test_cartesian_parity() {
  plainroot::graph_lua::Document document;
  std::string error;
  if (!plainroot::graph_lua::Document::create(example("sine.graph.lua").string(),
                                              document, &error)) {
    std::fprintf(stderr, "graph-lua contract: load sine: %s\n", error.c_str());
    return false;
  }
  if (document.chart_type() != PLAINROOT_GRAPH_LUA_CHART_CARTESIAN ||
      document.layer_count() != 1 || document.generation() != 1)
    return fail("Cartesian graph metadata is incorrect");

  plainroot_graph_lua_axis_v1 x_axis{};
  plainroot_graph_lua_axis_v1 y_axis{};
  x_axis.struct_size = sizeof(x_axis);
  y_axis.struct_size = sizeof(y_axis);
  if (!document.axis(0, &x_axis) || !document.axis(1, &y_axis) ||
      x_axis.domain_min != -6.28 || x_axis.domain_max != 6.28 ||
      y_axis.domain_min != -1.25 || y_axis.domain_max != 1.25)
    return fail("Cartesian axes were not read as declared");

  plainroot_graph_lua_layer_v1 spec_layer{};
  if (!read_layer(document, 0, &spec_layer) ||
      spec_layer.type != PLAINROOT_GRAPH_LUA_LAYER_LINE ||
      std::string_view(spec_layer.id_utf8, spec_layer.id_length) != "sine" ||
      std::string_view(spec_layer.select_action_id_utf8,
                       spec_layer.select_action_id_length) !=
          "graph.point.selected" ||
      spec_layer.sample_count != 5)
    return fail("Cartesian layer declaration is incorrect");

  std::vector<plainroot_graph_sample_v1> lua_samples;
  lua_samples.reserve(spec_layer.sample_count);
  for (std::size_t index = 0; index < spec_layer.sample_count; ++index) {
    const auto &sample = spec_layer.samples[index];
    lua_samples.push_back({sample.x, sample.y, sample.datum_id, sample.valid});
  }
  const std::array<plainroot_graph_sample_v1, 5> cpp_samples{{
      {-6.28, 0.003, 1, 1},
      {-3.14, -0.002, 2, 1},
      {0.0, 0.0, 3, 1},
      {3.14, 0.002, 4, 1},
      {6.28, -0.003, 5, 1},
  }};
  for (std::size_t index = 0; index < cpp_samples.size(); ++index) {
    if (lua_samples[index].x != cpp_samples[index].x ||
        lua_samples[index].y != cpp_samples[index].y ||
        lua_samples[index].datum_id != cpp_samples[index].datum_id)
      return fail("Lua specification samples differ from the C++ model");
  }

  CartesianTransform transform{
      Scale{ScaleType::linear, x_axis.domain_min, x_axis.domain_max, 0.0, 400.0},
      Scale{ScaleType::linear, y_axis.domain_min, y_axis.domain_max, 300.0, 0.0}};
  const Layer lua_layer{sizeof(plainroot_graph_layer_v1),
                        PLAINROOT_GRAPH_LAYER_LINE,
                        7,
                        lua_samples.data(),
                        static_cast<std::uint32_t>(lua_samples.size()),
                        0.0,
                        0.0,
                        0.0};
  const Layer cpp_layer{sizeof(plainroot_graph_layer_v1),
                        PLAINROOT_GRAPH_LAYER_LINE,
                        7,
                        cpp_samples.data(),
                        static_cast<std::uint32_t>(cpp_samples.size()),
                        0.0,
                        0.0,
                        0.0};
  std::array<Geometry, 8> lua_geometry{};
  std::array<Geometry, 8> cpp_geometry{};
  std::uint32_t lua_count = 0;
  std::uint32_t cpp_count = 0;
  if (plainroot::graph::layout_cartesian(
          transform, std::span<const Layer>(&lua_layer, 1), lua_geometry,
          &lua_count) != PLAINROOT_GRAPH_RESULT_OK ||
      plainroot::graph::layout_cartesian(
          transform, std::span<const Layer>(&cpp_layer, 1), cpp_geometry,
          &cpp_count) != PLAINROOT_GRAPH_RESULT_OK ||
      lua_count != cpp_count || lua_count != 4)
    return fail("Lua graph samples did not produce shared graph geometry");
  for (std::size_t index = 0; index < lua_count; ++index) {
    if (lua_geometry[index].type != cpp_geometry[index].type ||
        lua_geometry[index].datum_id != cpp_geometry[index].datum_id ||
        lua_geometry[index].next_datum_id != cpp_geometry[index].next_datum_id)
      return fail("Lua and C++ layout interaction IDs differ");
    for (std::size_t coordinate = 0; coordinate < 8; ++coordinate) {
      if (lua_geometry[index].points[coordinate] !=
          cpp_geometry[index].points[coordinate])
        return fail("Lua and C++ graph geometry differs");
    }
  }
  return true;
}

bool test_polar_and_live_data() {
  plainroot::graph_lua::Document pie;
  std::string error;
  if (!plainroot::graph_lua::Document::create(example("pie.graph.lua").string(),
                                              pie, &error)) {
    std::fprintf(stderr, "graph-lua contract: load pie: %s\n", error.c_str());
    return false;
  }
  plainroot_graph_lua_layer_v1 pie_layer{};
  if (pie.chart_type() != PLAINROOT_GRAPH_LUA_CHART_POLAR ||
      !read_layer(pie, 0, &pie_layer) || pie_layer.sample_count != 3 ||
      pie_layer.samples[0].y != 38.0 || pie_layer.samples[2].y != 35.0)
    return fail("polar slice values were not loaded");

  plainroot::graph_lua::Document live;
  if (!plainroot::graph_lua::Document::create(
          example("live-source.graph.lua").string(), live, &error)) {
    std::fprintf(stderr, "graph-lua contract: load live source: %s\n",
                 error.c_str());
    return false;
  }
  plainroot_graph_lua_layer_v1 live_layer{};
  if (!read_layer(live, 0, &live_layer) || live_layer.sample_count != 0 ||
      std::string_view(live_layer.data_source_utf8,
                       live_layer.data_source_length) != "system.cpu.percent")
    return fail("host data source metadata is incorrect");

  const std::array<plainroot_graph_lua_sample_v1, 2> source_samples{{
      {1.0, 23.0, 11, 1}, {2.0, 37.0, 12, 1}}};
  if (live.set_source_samples("system.cpu.percent", source_samples.data(),
                              source_samples.size(), &error) !=
      PLAINROOT_GRAPH_LUA_RESULT_OK ||
      !read_layer(live, 0, &live_layer) || live_layer.sample_count != 2 ||
      live_layer.samples[1].y != 37.0)
    return fail("valid source samples were not published");

  const std::array<plainroot_graph_lua_sample_v1, 2> invalid_samples{{
      {3.0, 49.0, 9, 1}, {4.0, 51.0, 9, 1}}};
  if (live.set_source_samples("system.cpu.percent", invalid_samples.data(),
                              invalid_samples.size(), &error) !=
      PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT ||
      !read_layer(live, 0, &live_layer) || live_layer.sample_count != 2 ||
      live_layer.samples[0].datum_id != 11 ||
      live_layer.samples[1].datum_id != 12)
    return fail("invalid source replacement changed active data");

  std::vector<plainroot_graph_lua_sample_v1> too_many_per_layer(
      PLAINROOT_GRAPH_LUA_MAX_SAMPLES_PER_LAYER_V1 + 1U);
  if (live.set_source_samples("system.cpu.percent", too_many_per_layer.data(),
                              too_many_per_layer.size(), &error) !=
          PLAINROOT_GRAPH_LUA_RESULT_LIMIT_EXCEEDED ||
      !read_layer(live, 0, &live_layer) || live_layer.sample_count != 2 ||
      live_layer.samples[0].datum_id != 11 ||
      live_layer.samples[1].datum_id != 12)
    return fail("per-layer limit rejection changed active source data");
  return true;
}

bool write_multi_source(const std::filesystem::path &path) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output) return false;
  output << R"lua(return {
  version = 1,
  chart = 'cartesian',
  axes = {
    x = { scale = 'linear', min = 0, max = 50000 },
    y = { scale = 'linear', min = 0, max = 100 },
  },
  layers = {
    { id = 'first', type = 'line', data_source = 'telemetry.first' },
    { id = 'second', type = 'line', data_source = 'telemetry.second' },
    { id = 'third', type = 'line', data_source = 'telemetry.third' },
  },
}
)lua";
  output.close();
  return output.good();
}

bool test_streaming_sample_limits() {
  std::array<char, 64> template_path{};
  std::snprintf(template_path.data(), template_path.size(),
                "/tmp/plainroot-graph-lua-stream-%ld-XXXXXX",
                static_cast<long>(getpid()));
  char *created = mkdtemp(template_path.data());
  if (created == nullptr)
    return fail("unable to create stream limit directory");
  const std::filesystem::path directory(created);
  const auto path = directory / "stream.graph.lua";
  bool ok = write_multi_source(path);
  {
    plainroot::graph_lua::Document document;
    std::string error;
    ok = ok && plainroot::graph_lua::Document::create(path.string(), document,
                                                      &error);
    if (!ok) {
      std::fprintf(stderr,
                   "graph-lua contract: create stream limit source: %s\n",
                   error.c_str());
    } else {
      constexpr std::size_t kMaximumPerLayer =
          PLAINROOT_GRAPH_LUA_MAX_SAMPLES_PER_LAYER_V1;
      std::vector<plainroot_graph_lua_sample_v1> samples(kMaximumPerLayer);
      for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] = {static_cast<double>(index),
                          static_cast<double>(index % 100U), index + 1U, 1};
      }
      const auto accepted_first = document.set_source_samples(
          "telemetry.first", samples.data(), samples.size(), &error);
      const auto accepted_second = document.set_source_samples(
          "telemetry.second", samples.data(), samples.size(), &error);
      ok = accepted_first == PLAINROOT_GRAPH_LUA_RESULT_OK &&
           accepted_second == PLAINROOT_GRAPH_LUA_RESULT_OK;
      for (std::size_t index = 0; ok && index < 2; ++index) {
        plainroot_graph_lua_layer_v1 layer{};
        ok = read_layer(document, index, &layer) &&
             layer.sample_count == kMaximumPerLayer &&
             layer.samples[kMaximumPerLayer - 1U].datum_id ==
                 kMaximumPerLayer;
      }

      const plainroot_graph_lua_sample_v1 extra{
          static_cast<double>(samples.size()), 42.0, samples.size() + 1U, 1};
      const auto rejected = document.set_source_samples(
          "telemetry.third", &extra, 1, &error);
      ok = ok && rejected == PLAINROOT_GRAPH_LUA_RESULT_LIMIT_EXCEEDED;
      for (std::size_t index = 0; ok && index < document.layer_count(); ++index) {
        plainroot_graph_lua_layer_v1 layer{};
        const std::size_t expected_count = index < 2 ? kMaximumPerLayer : 0;
        ok = read_layer(document, index, &layer) &&
             layer.sample_count == expected_count;
        if (ok && index < 2) {
          ok = layer.samples[kMaximumPerLayer - 1U].datum_id ==
                   kMaximumPerLayer &&
               layer.samples[kMaximumPerLayer - 1U].y ==
                   static_cast<double>((kMaximumPerLayer - 1U) % 100U);
        }
      }
    }
  }
  std::filesystem::remove_all(directory);
  return ok || fail("aggregate live-source limit is not bounded atomically");
}

bool write_source(const std::filesystem::path &path, std::string_view layer_id,
                  bool include_axes, double sample_y) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output) return false;
  output << "return { version = 1, chart = 'cartesian', ";
  if (include_axes)
    output << "axes = { x = { scale = 'linear', min = -1, max = 1 }, "
              "y = { scale = 'linear', min = -2, max = 2 } }, ";
  output << "layers = { { id = '" << layer_id
         << "', type = 'line', samples = { "
            "{ datum_id = 1, x = 0, y = "
         << sample_y << " } } } } }\n";
  output.close();
  return output.good();
}

bool test_transactional_reload() {
  std::array<char, 64> template_path{};
  std::snprintf(template_path.data(), template_path.size(),
                "/tmp/plainroot-graph-lua-%ld-XXXXXX",
                static_cast<long>(getpid()));
  char *created = mkdtemp(template_path.data());
  if (created == nullptr) return fail("unable to create temporary directory");
  const std::filesystem::path directory(created);
  const auto path = directory / "demo.graph.lua";
  bool ok = write_source(path, "original", true, 1.0);
  plainroot_graph_lua_load_options_v1 options{
      sizeof(plainroot_graph_lua_load_options_v1), 2, nullptr};
  plainroot::graph_lua::Document document;
  std::string error;
  ok = ok && plainroot::graph_lua::Document::create(path.string(), document,
                                                     &error, &options);
  if (!ok) {
    std::fprintf(stderr, "graph-lua contract: create reload test: %s\n",
                 error.c_str());
    std::filesystem::remove_all(directory);
    return false;
  }
  const auto first_generation = document.generation();

  if (!write_source(path, "invalid", false, 2.0)) {
    std::filesystem::remove_all(directory);
    return fail("unable to write invalid reload candidate");
  }
  bool observed_rejection = false;
  const auto invalid_deadline = std::chrono::steady_clock::now() + 3s;
  while (std::chrono::steady_clock::now() < invalid_deadline) {
    std::string dispatch_error;
    const auto result = document.dispatch(0, nullptr, nullptr, &dispatch_error);
    if (result == PLAINROOT_GRAPH_LUA_RESULT_INVALID_SPEC) {
      observed_rejection = true;
      break;
    }
    std::this_thread::sleep_for(5ms);
  }
  plainroot_graph_lua_layer_v1 active_layer{};
  if (!observed_rejection || document.generation() != first_generation ||
      !read_layer(document, 0, &active_layer) ||
      std::string_view(active_layer.id_utf8, active_layer.id_length) !=
          "original") {
    std::filesystem::remove_all(directory);
    return fail("invalid graph reload replaced the active specification");
  }

  if (!write_source(path, "replacement", true, -1.0)) {
    std::filesystem::remove_all(directory);
    return fail("unable to write valid reload candidate");
  }
  bool observed_reload = false;
  const auto valid_deadline = std::chrono::steady_clock::now() + 3s;
  while (std::chrono::steady_clock::now() < valid_deadline) {
    bool reloaded = false;
    std::string dispatch_error;
    const auto result = document.dispatch(0, nullptr, &reloaded,
                                         &dispatch_error);
    if (result == PLAINROOT_GRAPH_LUA_RESULT_OK && reloaded) {
      observed_reload = true;
      break;
    }
    std::this_thread::sleep_for(5ms);
  }
  const bool replacement_active =
      observed_reload && document.generation() == first_generation + 1 &&
      read_layer(document, 0, &active_layer) &&
      std::string_view(active_layer.id_utf8, active_layer.id_length) ==
          "replacement" &&
      active_layer.samples[0].y == -1.0;
  std::filesystem::remove_all(directory);
  if (!replacement_active)
    return fail("valid graph reload did not replace the active specification");
  return true;
}

}  // namespace

int main() {
  if (!test_cartesian_parity() || !test_polar_and_live_data() ||
      !test_streaming_sample_limits() || !test_transactional_reload())
    return 1;
  return 0;
}
