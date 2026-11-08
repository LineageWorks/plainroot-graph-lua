#pragma once

#include <plainroot/config/config.hpp>
#include <plainroot/graph_lua/graph_lua.h>

#include <cstdint>
#include <string>
#include <vector>

namespace plainroot::graph_lua::detail {

struct Layer final {
  std::string id;
  std::string data_source;
  std::string select_action_id;
  std::uint32_t type = 0;
  double baseline = 0.0;
  double bar_width = 0.0;
  double point_radius = 0.0;
  std::vector<plainroot_graph_lua_sample_v1> samples;
};

struct Spec final {
  std::uint32_t chart_type = PLAINROOT_GRAPH_LUA_CHART_CARTESIAN;
  plainroot_graph_lua_axis_v1 x_axis{sizeof(plainroot_graph_lua_axis_v1),
                                     PLAINROOT_GRAPH_SCALE_LINEAR, 0.0, 1.0};
  plainroot_graph_lua_axis_v1 y_axis{sizeof(plainroot_graph_lua_axis_v1),
                                     PLAINROOT_GRAPH_SCALE_LINEAR, 0.0, 1.0};
  std::vector<Layer> layers;
};

bool parse_spec(const plainroot::config::DocumentView &document, Spec *spec,
                std::string *error);

bool validate_samples(std::uint32_t chart_type, const Layer &layer,
                      const plainroot_graph_lua_sample_v1 *samples,
                      std::size_t sample_count, std::string *error);

}  // namespace plainroot::graph_lua::detail
