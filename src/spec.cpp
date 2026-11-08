#include "spec.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>
#include <unordered_set>

namespace plainroot::graph_lua::detail {
namespace {

using Node = plainroot_config_schema_node_v1;
using Type = plainroot_config_value_type_v1;

constexpr std::uint32_t kRequired = PLAINROOT_CONFIG_SCHEMA_REQUIRED;
constexpr std::uint32_t kMin = PLAINROOT_CONFIG_SCHEMA_HAS_MINIMUM;
constexpr std::uint32_t kMax = PLAINROOT_CONFIG_SCHEMA_HAS_MAXIMUM;
constexpr std::uint32_t kMinCount = PLAINROOT_CONFIG_SCHEMA_HAS_MIN_COUNT;
constexpr std::uint32_t kMaxCount = PLAINROOT_CONFIG_SCHEMA_HAS_MAX_COUNT;

const Node kAxisMembers[] = {
    {sizeof(Node), "max", PLAINROOT_CONFIG_VALUE_NUMBER, kRequired, 0.0, 0.0,
     0, 0, nullptr, 0, nullptr},
    {sizeof(Node), "min", PLAINROOT_CONFIG_VALUE_NUMBER, kRequired, 0.0, 0.0,
     0, 0, nullptr, 0, nullptr},
    {sizeof(Node), "scale", PLAINROOT_CONFIG_VALUE_STRING, kRequired, 0.0,
     0.0, 0, 0, nullptr, 0, nullptr},
};
const Node kAxesMembers[] = {
    {sizeof(Node), "x", PLAINROOT_CONFIG_VALUE_OBJECT, kRequired, 0.0, 0.0,
     0, 0, kAxisMembers, std::size(kAxisMembers), nullptr},
    {sizeof(Node), "y", PLAINROOT_CONFIG_VALUE_OBJECT, kRequired, 0.0, 0.0,
     0, 0, kAxisMembers, std::size(kAxisMembers), nullptr},
};
const Node kAxesSchema{sizeof(Node), nullptr, PLAINROOT_CONFIG_VALUE_OBJECT, 0,
                       0.0, 0.0, 0, 0, kAxesMembers,
                       std::size(kAxesMembers), nullptr};

const Node kSampleMembers[] = {
    {sizeof(Node), "datum_id", PLAINROOT_CONFIG_VALUE_INTEGER, kRequired | kMin,
     1.0, 0.0, 0, 0, nullptr, 0, nullptr},
    {sizeof(Node), "valid", PLAINROOT_CONFIG_VALUE_BOOLEAN, 0, 0.0, 0.0, 0,
     0, nullptr, 0, nullptr},
    {sizeof(Node), "value", PLAINROOT_CONFIG_VALUE_NUMBER, 0, 0.0, 0.0, 0, 0,
     nullptr, 0, nullptr},
    {sizeof(Node), "x", PLAINROOT_CONFIG_VALUE_NUMBER, 0, 0.0, 0.0, 0, 0,
     nullptr, 0, nullptr},
    {sizeof(Node), "y", PLAINROOT_CONFIG_VALUE_NUMBER, 0, 0.0, 0.0, 0, 0,
     nullptr, 0, nullptr},
};
const Node kSampleSchema{sizeof(Node), nullptr, PLAINROOT_CONFIG_VALUE_OBJECT, 0,
                         0.0, 0.0, 0, 0, kSampleMembers,
                         std::size(kSampleMembers), nullptr};
const Node kLayerMembers[] = {
    {sizeof(Node), "action_id", PLAINROOT_CONFIG_VALUE_STRING, kMaxCount, 0.0,
     0.0, 0, PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1, nullptr, 0, nullptr},
    {sizeof(Node), "bar_width", PLAINROOT_CONFIG_VALUE_NUMBER, 0, 0.0, 0.0,
     0, 0, nullptr, 0, nullptr},
    {sizeof(Node), "baseline", PLAINROOT_CONFIG_VALUE_NUMBER, 0, 0.0, 0.0, 0,
     0, nullptr, 0, nullptr},
    {sizeof(Node), "data_source", PLAINROOT_CONFIG_VALUE_STRING, kMaxCount, 0.0,
     0.0, 1, PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1, nullptr, 0, nullptr},
    {sizeof(Node), "id", PLAINROOT_CONFIG_VALUE_STRING,
     kRequired | kMinCount | kMaxCount, 0.0, 0.0, 1,
     PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1, nullptr, 0, nullptr},
    {sizeof(Node), "point_radius", PLAINROOT_CONFIG_VALUE_NUMBER, 0, 0.0, 0.0,
     0, 0, nullptr, 0, nullptr},
    {sizeof(Node), "samples", PLAINROOT_CONFIG_VALUE_ARRAY, 0, 0.0, 0.0, 0,
     PLAINROOT_GRAPH_LUA_MAX_SAMPLES_PER_LAYER_V1, nullptr, 0,
     &kSampleSchema},
    {sizeof(Node), "type", PLAINROOT_CONFIG_VALUE_STRING, kRequired, 0.0, 0.0,
     0, 0, nullptr, 0, nullptr},
};
const Node kLayerSchema{sizeof(Node), nullptr, PLAINROOT_CONFIG_VALUE_OBJECT, 0,
                        0.0, 0.0, 0, 0, kLayerMembers,
                        std::size(kLayerMembers), nullptr};
const Node kRootMembers[] = {
    {sizeof(Node), "axes", PLAINROOT_CONFIG_VALUE_OBJECT, 0, 0.0, 0.0, 0, 0,
     kAxesMembers, std::size(kAxesMembers), nullptr},
    {sizeof(Node), "chart", PLAINROOT_CONFIG_VALUE_STRING,
     kRequired | kMinCount | kMaxCount, 0.0, 0.0, 1, 16, nullptr, 0, nullptr},
    {sizeof(Node), "layers", PLAINROOT_CONFIG_VALUE_ARRAY, kRequired | kMinCount |
         kMaxCount, 0.0, 0.0, 1, PLAINROOT_GRAPH_LUA_MAX_LAYERS_V1, nullptr,
     0, &kLayerSchema},
    {sizeof(Node), "version", PLAINROOT_CONFIG_VALUE_INTEGER,
     kRequired | kMin | kMax, 1.0, 1.0, 0, 0, nullptr, 0, nullptr},
};
const Node kRootSchema{sizeof(Node), nullptr, PLAINROOT_CONFIG_VALUE_OBJECT, 0,
                       0.0, 0.0, 0, 0, kRootMembers,
                       std::size(kRootMembers), nullptr};

void set_error(std::string *error, std::string message) {
  if (error != nullptr) *error = std::move(message);
}

bool read_number(plainroot::config::ValueView value, double *output) {
  if (output == nullptr) return false;
  double number = 0.0;
  if (value.number(&number)) {
    *output = number;
    return std::isfinite(number);
  }
  std::int64_t integer = 0;
  if (value.integer(&integer)) {
    *output = static_cast<double>(integer);
    return true;
  }
  return false;
}

bool identifier(std::string_view value) {
  if (value.empty() ||
      value.size() > PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1)
    return false;
  for (const unsigned char ch : value) {
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.' ||
        ch == ':')
      continue;
    return false;
  }
  return true;
}

bool parse_axis(plainroot::config::ValueView value,
                plainroot_graph_lua_axis_v1 *axis, std::string *error) {
  if (axis == nullptr) return false;
  const auto scale = value.get("scale").string();
  if (scale == "linear") {
    axis->scale_type = PLAINROOT_GRAPH_SCALE_LINEAR;
  } else if (scale == "log10") {
    axis->scale_type = PLAINROOT_GRAPH_SCALE_LOG10;
  } else {
    set_error(error, "axis scale must be 'linear' or 'log10'");
    return false;
  }
  if (!read_number(value.get("min"), &axis->domain_min) ||
      !read_number(value.get("max"), &axis->domain_max)) {
    set_error(error, "axis limits must be finite numbers");
    return false;
  }
  plainroot_graph_scale_v1 scale_value{
      sizeof(plainroot_graph_scale_v1), axis->scale_type, axis->domain_min,
      axis->domain_max, 0.0, 1.0};
  if (plainroot_graph_scale_validate_v1(&scale_value) !=
      PLAINROOT_GRAPH_RESULT_OK) {
    set_error(error, "axis limits are invalid for the selected scale");
    return false;
  }
  return true;
}

bool parse_sample(plainroot::config::ValueView value, std::uint32_t chart_type,
                  plainroot_graph_lua_sample_v1 *sample,
                  std::string *error) {
  if (sample == nullptr) return false;
  std::int64_t datum_id = 0;
  if (!value.get("datum_id").integer(&datum_id) || datum_id <= 0) {
    set_error(error, "sample datum_id must be a positive integer");
    return false;
  }
  sample->datum_id = static_cast<std::uint64_t>(datum_id);

  bool valid = true;
  const auto valid_member = value.get("valid");
  if (valid_member.valid()) {
    bool boolean = false;
    if (!valid_member.boolean(&boolean)) {
      set_error(error, "sample valid must be a boolean");
      return false;
    }
    valid = boolean != 0;
  }
  sample->valid = valid ? 1U : 0U;
  if (chart_type == PLAINROOT_GRAPH_LUA_CHART_CARTESIAN &&
      value.get("value").valid()) {
    set_error(error, "Cartesian samples cannot contain a polar value");
    return false;
  }
  if (chart_type == PLAINROOT_GRAPH_LUA_CHART_POLAR &&
      (value.get("x").valid() || value.get("y").valid())) {
    set_error(error, "polar samples use value instead of x or y");
    return false;
  }

  if (!valid) {
    sample->x = 0.0;
    sample->y = 0.0;
    return true;
  }
  if (chart_type == PLAINROOT_GRAPH_LUA_CHART_CARTESIAN) {
    if (!read_number(value.get("x"), &sample->x) ||
        !read_number(value.get("y"), &sample->y)) {
      set_error(error, "Cartesian samples require finite x and y values");
      return false;
    }
  } else {
    if (!read_number(value.get("value"), &sample->y) || sample->y < 0.0) {
      set_error(error, "polar samples require a finite nonnegative value");
      return false;
    }
    sample->x = 0.0;
  }
  return true;
}

std::uint32_t layer_type(std::string_view type) {
  if (type == "line") return PLAINROOT_GRAPH_LUA_LAYER_LINE;
  if (type == "area") return PLAINROOT_GRAPH_LUA_LAYER_AREA;
  if (type == "scatter") return PLAINROOT_GRAPH_LUA_LAYER_SCATTER;
  if (type == "bar") return PLAINROOT_GRAPH_LUA_LAYER_BAR;
  if (type == "pie") return PLAINROOT_GRAPH_LUA_LAYER_PIE;
  return 0;
}

}  // namespace

bool parse_spec(const plainroot::config::DocumentView &document, Spec *spec,
                std::string *error) {
  if (!document.valid() || spec == nullptr) {
    set_error(error, "configuration document is missing");
    return false;
  }
  plainroot::config::Diagnostics diagnostics;
  if (!document.validate(kRootSchema, &diagnostics)) {
    if (diagnostics.size() != 0) {
      const auto [path, message] = diagnostics.at(0);
      set_error(error, std::string(path) + ": " + std::string(message));
    } else {
      set_error(error, "unable to validate graph configuration");
    }
    return false;
  }

  Spec candidate;
  const auto root = document.root();
  const auto chart = root.get("chart").string();
  if (chart == "cartesian") {
    candidate.chart_type = PLAINROOT_GRAPH_LUA_CHART_CARTESIAN;
    const auto axes = root.get("axes");
    if (!axes.valid()) {
      set_error(error, "Cartesian charts require x and y axes");
      return false;
    }
    if (!parse_axis(axes.get("x"), &candidate.x_axis, error) ||
        !parse_axis(axes.get("y"), &candidate.y_axis, error))
      return false;
  } else if (chart == "polar") {
    candidate.chart_type = PLAINROOT_GRAPH_LUA_CHART_POLAR;
    if (root.get("axes").valid()) {
      set_error(error, "polar charts do not have Cartesian axes");
      return false;
    }
  } else {
    set_error(error, "chart must be 'cartesian' or 'polar'");
    return false;
  }

  const auto layers = root.get("layers");
  candidate.layers.reserve(layers.size());
  std::unordered_set<std::string> layer_ids;
  std::size_t total_samples = 0;
  for (std::size_t layer_index = 0; layer_index < layers.size();
       ++layer_index) {
    const auto value = layers.at(layer_index);
    Layer layer;
    const auto id = value.get("id").string();
    if (!identifier(id)) {
      set_error(error, "layer id must be a short ASCII identifier");
      return false;
    }
    layer.id.assign(id);
    if (!layer_ids.insert(layer.id).second) {
      set_error(error, "layer ids must be unique");
      return false;
    }
    layer.type = layer_type(value.get("type").string());
    if (layer.type == 0 ||
        (candidate.chart_type == PLAINROOT_GRAPH_LUA_CHART_CARTESIAN &&
         layer.type == PLAINROOT_GRAPH_LUA_LAYER_PIE) ||
        (candidate.chart_type == PLAINROOT_GRAPH_LUA_CHART_POLAR &&
         layer.type != PLAINROOT_GRAPH_LUA_LAYER_PIE)) {
      set_error(error, "layer type is not supported by this chart");
      return false;
    }

    const auto source = value.get("data_source");
    if (source.valid()) {
      const auto source_id = source.string();
      if (!identifier(source_id)) {
        set_error(error, "data_source must be a short ASCII identifier");
        return false;
      }
      layer.data_source.assign(source_id);
    }
    const auto action = value.get("action_id");
    if (action.valid()) {
      const auto action_id = action.string();
      if (!identifier(action_id)) {
        set_error(error, "action_id must be a short ASCII identifier");
        return false;
      }
      layer.select_action_id.assign(action_id);
    }

    const auto baseline = value.get("baseline");
    if (baseline.valid() && !read_number(baseline, &layer.baseline)) {
      set_error(error, "layer baseline must be finite");
      return false;
    }
    const auto bar_width = value.get("bar_width");
    if (bar_width.valid() &&
        (!read_number(bar_width, &layer.bar_width) || layer.bar_width <= 0.0)) {
      set_error(error, "bar_width must be finite and positive");
      return false;
    }
    const auto point_radius = value.get("point_radius");
    if (point_radius.valid() &&
        (!read_number(point_radius, &layer.point_radius) ||
         layer.point_radius <= 0.0)) {
      set_error(error, "point_radius must be finite and positive");
      return false;
    }
    if (layer.type == PLAINROOT_GRAPH_LUA_LAYER_BAR && layer.bar_width <= 0.0) {
      set_error(error, "bar layers require a positive bar_width");
      return false;
    }
    if (layer.type == PLAINROOT_GRAPH_LUA_LAYER_SCATTER &&
        layer.point_radius <= 0.0) {
      set_error(error, "scatter layers require a positive point_radius");
      return false;
    }
    if (candidate.chart_type == PLAINROOT_GRAPH_LUA_CHART_CARTESIAN &&
        candidate.y_axis.scale_type == PLAINROOT_GRAPH_SCALE_LOG10 &&
        (layer.type == PLAINROOT_GRAPH_LUA_LAYER_AREA ||
         layer.type == PLAINROOT_GRAPH_LUA_LAYER_BAR) &&
        layer.baseline <= 0.0) {
      set_error(error, "area and bar baselines must be positive on log10 axes");
      return false;
    }

    const auto samples = value.get("samples");
    if (samples.valid()) {
      layer.samples.reserve(samples.size());
      std::unordered_set<std::uint64_t> datum_ids;
      for (std::size_t sample_index = 0; sample_index < samples.size();
           ++sample_index) {
        plainroot_graph_lua_sample_v1 sample{};
        if (!parse_sample(samples.at(sample_index), candidate.chart_type,
                          &sample, error))
          return false;
        if (candidate.chart_type == PLAINROOT_GRAPH_LUA_CHART_POLAR)
          sample.x = static_cast<double>(sample_index);
        if (!datum_ids.insert(sample.datum_id).second) {
          set_error(error, "datum ids must be unique within each layer");
          return false;
        }
        layer.samples.push_back(sample);
      }
    }
    if (!layer.data_source.empty() && !layer.samples.empty()) {
      set_error(error, "a layer uses either samples or a data_source, not both");
      return false;
    }
    if (layer.data_source.empty() && layer.samples.empty()) {
      set_error(error, "a layer requires samples or a data_source");
      return false;
    }
    if (!layer.data_source.empty() &&
        value.get("samples").valid() && value.get("samples").size() != 0) {
      set_error(error, "data_source layers cannot declare static samples");
      return false;
    }
    total_samples += layer.samples.size();
    if (total_samples > PLAINROOT_GRAPH_LUA_MAX_TOTAL_SAMPLES_V1) {
      set_error(error, "graph sample limit exceeded");
      return false;
    }
    candidate.layers.push_back(std::move(layer));
  }

  *spec = std::move(candidate);
  if (error != nullptr) error->clear();
  return true;
}

bool validate_samples(std::uint32_t chart_type, const Layer &layer,
                      const plainroot_graph_lua_sample_v1 *samples,
                      std::size_t sample_count, std::string *error) {
  if ((chart_type == PLAINROOT_GRAPH_LUA_CHART_POLAR &&
       layer.type != PLAINROOT_GRAPH_LUA_LAYER_PIE) ||
      (chart_type == PLAINROOT_GRAPH_LUA_CHART_CARTESIAN &&
       layer.type == PLAINROOT_GRAPH_LUA_LAYER_PIE)) {
    set_error(error, "source samples do not match the chart layer type");
    return false;
  }
  if (sample_count > PLAINROOT_GRAPH_LUA_MAX_SAMPLES_PER_LAYER_V1 ||
      (sample_count != 0 && samples == nullptr)) {
    set_error(error, "data source sample limit exceeded");
    return false;
  }
  std::unordered_set<std::uint64_t> datum_ids;
  for (std::size_t index = 0; index < sample_count; ++index) {
    const auto &sample = samples[index];
    if (sample.datum_id == 0 || sample.valid > 1 ||
        !datum_ids.insert(sample.datum_id).second) {
      set_error(error, "source samples require unique positive datum ids");
      return false;
    }
    if (sample.valid == 0) continue;
    if (!std::isfinite(sample.x) || !std::isfinite(sample.y) ||
        (chart_type == PLAINROOT_GRAPH_LUA_CHART_POLAR && sample.y < 0.0)) {
      set_error(error, "source samples must contain finite graph values");
      return false;
    }
  }
  if (error != nullptr) error->clear();
  return true;
}

}  // namespace plainroot::graph_lua::detail
