#include "spec.hpp"

#include <plainroot/config/config.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

struct plainroot_graph_lua_document final {
  std::thread::id owner_thread = std::this_thread::get_id();
  plainroot::config::ReloadableDocument source;
  const plainroot_core_fs_root *directory = nullptr;
  std::string relative_path;
  plainroot_config_load_options_v1 directory_options{};
  uint64_t directory_generation = 0;
  plainroot::graph_lua::detail::Spec current;
  plainroot::graph_lua::detail::Spec candidate;
  std::string candidate_error;
  bool candidate_ready = false;
  bool candidate_rejected = false;
};

namespace {

using plainroot::graph_lua::detail::Layer;
using plainroot::graph_lua::detail::Spec;

void copy_error(char *buffer, std::size_t size, std::string_view message) {
  if (buffer == nullptr || size == 0) return;
  const auto length = std::min(size - 1, message.size());
  if (length != 0) std::memcpy(buffer, message.data(), length);
  buffer[length] = '\0';
}

bool on_owner_thread(const plainroot_graph_lua_document *document) {
  return document != nullptr &&
         document->owner_thread == std::this_thread::get_id();
}

plainroot_graph_lua_result_v1 preserve_data_sources(
    const Spec &previous, Spec *replacement) {
  if (replacement == nullptr || previous.chart_type != replacement->chart_type)
    return PLAINROOT_GRAPH_LUA_RESULT_OK;
  std::size_t total = 0;
  for (const auto &layer : replacement->layers) total += layer.samples.size();
  for (auto &layer : replacement->layers) {
    if (layer.data_source.empty()) continue;
    const auto old = std::find_if(
        previous.layers.begin(), previous.layers.end(), [&](const auto &value) {
          return value.id == layer.id && value.data_source == layer.data_source &&
                 value.type == layer.type;
        });
    if (old == previous.layers.end() || old->samples.empty()) continue;
    std::string ignored_error;
    if (!plainroot::graph_lua::detail::validate_samples(
            replacement->chart_type, layer, old->samples.data(),
            old->samples.size(), &ignored_error))
      continue;
    if (total - layer.samples.size() + old->samples.size() >
        PLAINROOT_GRAPH_LUA_MAX_TOTAL_SAMPLES_V1)
      return PLAINROOT_GRAPH_LUA_RESULT_LIMIT_EXCEEDED;
    total = total - layer.samples.size() + old->samples.size();
    layer.samples = old->samples;
  }
  return PLAINROOT_GRAPH_LUA_RESULT_OK;
}

bool parse_candidate(const plainroot::config::DocumentView &source,
                     const Spec &current, Spec *candidate, std::string *error) {
  if (!plainroot::graph_lua::detail::parse_spec(source, candidate, error)) return false;
  if (preserve_data_sources(current, candidate) != PLAINROOT_GRAPH_LUA_RESULT_OK) {
    *error = "runtime data exceeds graph sample limits after reload";
    return false;
  }
  return true;
}

}  // namespace

extern "C" {

uint32_t plainroot_graph_lua_abi_version(void) {
  return PLAINROOT_GRAPH_LUA_ABI_VERSION;
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_create_v1(
    const char *path_utf8,
    const plainroot_graph_lua_load_options_v1 *options,
    plainroot_graph_lua_document **output, char *error_buffer,
    size_t error_buffer_size) {
  if (output != nullptr) *output = nullptr;
  if (path_utf8 == nullptr || path_utf8[0] == '\0' || output == nullptr) {
    copy_error(error_buffer, error_buffer_size,
               "a source path and output pointer are required");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }
  if (options != nullptr &&
      options->struct_size <
          offsetof(plainroot_graph_lua_load_options_v1, config_options) +
              sizeof(options->config_options)) {
    copy_error(error_buffer, error_buffer_size,
               "load options structure is too small");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }

  const std::uint32_t debounce =
      options == nullptr ? 0U : options->debounce_milliseconds;
  const auto *config_options =
      options == nullptr ? nullptr : options->config_options;
  if (debounce > 60000U) {
    copy_error(error_buffer, error_buffer_size,
               "reload debounce must be at most 60000 milliseconds");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }

  try {
    auto document = std::make_unique<plainroot_graph_lua_document>();
    std::string error;
    const auto validator = [raw = document.get()](
                               const plainroot::config::DocumentView &view,
                               std::string *validator_error) {
      raw->candidate_ready = false;
      raw->candidate_rejected = false;
      raw->candidate_error.clear();
      if (!parse_candidate(view, raw->current, &raw->candidate, &raw->candidate_error)) {
        raw->candidate_rejected = true;
        if (validator_error != nullptr)
          *validator_error = raw->candidate_error;
        return false;
      }
      raw->candidate_ready = true;
      return true;
    };

    if (!plainroot::config::ReloadableDocument::create(
            path_utf8, document->source, debounce, validator, &error,
            config_options)) {
      copy_error(error_buffer, error_buffer_size,
                 document->candidate_rejected &&
                         !document->candidate_error.empty()
                     ? document->candidate_error
                     : error);
      return document->candidate_rejected
                 ? PLAINROOT_GRAPH_LUA_RESULT_INVALID_SPEC
                 : PLAINROOT_GRAPH_LUA_RESULT_CONFIG_ERROR;
    }
    if (!document->candidate_ready) {
      copy_error(error_buffer, error_buffer_size,
                 "initial graph configuration was not validated");
      return PLAINROOT_GRAPH_LUA_RESULT_INVALID_SPEC;
    }
    document->current = std::move(document->candidate);
    document->candidate_ready = false;
    *output = document.release();
    copy_error(error_buffer, error_buffer_size, {});
    return PLAINROOT_GRAPH_LUA_RESULT_OK;
  } catch (const std::bad_alloc &) {
    copy_error(error_buffer, error_buffer_size, "not enough memory");
    return PLAINROOT_GRAPH_LUA_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    copy_error(error_buffer, error_buffer_size,
               "unable to create graph configuration document");
    return PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR;
  }
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_create_at_v1(
    const plainroot_core_fs_root *root, const char *relative_path_utf8,
    const plainroot_config_load_options_v1 *options,
    plainroot_graph_lua_document **output, char *error_buffer,
    size_t error_buffer_size) {
  if (output != nullptr) *output = nullptr;
  if (root == nullptr || relative_path_utf8 == nullptr ||
      relative_path_utf8[0] == '\0' || relative_path_utf8[0] == '/' || output == nullptr ||
      (options != nullptr && (options->struct_size < sizeof(*options) ||
                             options->include_root_count != 0))) {
    copy_error(error_buffer, error_buffer_size,
               "a directory grant, relative source path and output pointer are required");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }
  try {
    auto document = std::make_unique<plainroot_graph_lua_document>();
    document->directory = root;
    document->relative_path = relative_path_utf8;
    if (options != nullptr) document->directory_options = *options;
    document->directory_options.struct_size = sizeof(document->directory_options);
    document->directory_options.include_roots = nullptr;
    const auto result = plainroot_graph_lua_document_reload_at_v1(
        document.get(), error_buffer, error_buffer_size);
    if (result == PLAINROOT_GRAPH_LUA_RESULT_OK) *output = document.release();
    return result;
  } catch (const std::bad_alloc &) {
    copy_error(error_buffer, error_buffer_size, "not enough memory");
    return PLAINROOT_GRAPH_LUA_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    copy_error(error_buffer, error_buffer_size, "unable to create graph configuration document");
    return PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR;
  }
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_reload_at_v1(
    plainroot_graph_lua_document *document, char *error_buffer,
    size_t error_buffer_size) {
  if (document == nullptr || document->directory == nullptr) {
    copy_error(error_buffer, error_buffer_size, "a directory-scoped graph document is required");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }
  if (!on_owner_thread(document)) return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;

  try {
    plainroot_config_document *read = nullptr;
    const auto loaded = plainroot_config_document_load_lua_at_v1(
        document->directory, document->relative_path.c_str(),
        &document->directory_options, &read, error_buffer, error_buffer_size);
    if (loaded != PLAINROOT_CONFIG_RESULT_OK) return PLAINROOT_GRAPH_LUA_RESULT_CONFIG_ERROR;
    const std::unique_ptr<plainroot_config_document, decltype(&plainroot_config_document_destroy)>
        source(read, plainroot_config_document_destroy);
    std::string error;
    Spec candidate;
    if (!parse_candidate(plainroot::config::DocumentView(source.get()),
                         document->current, &candidate, &error)) {
      copy_error(error_buffer, error_buffer_size, error);
      return PLAINROOT_GRAPH_LUA_RESULT_INVALID_SPEC;
    }
    document->current = std::move(candidate);
    if (document->directory_generation != std::numeric_limits<uint64_t>::max())
      ++document->directory_generation;
    copy_error(error_buffer, error_buffer_size, {});
    return PLAINROOT_GRAPH_LUA_RESULT_OK;
  } catch (const std::bad_alloc &) {
    copy_error(error_buffer, error_buffer_size, "not enough memory");
    return PLAINROOT_GRAPH_LUA_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    copy_error(error_buffer, error_buffer_size, "unable to reload graph configuration document");
    return PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR;
  }
}

int plainroot_graph_lua_document_notification_fd_v1(
    const plainroot_graph_lua_document *document) {
  return on_owner_thread(document) ? document->source.notification_fd() : -1;
}

int32_t plainroot_graph_lua_document_next_timeout_ms_v1(
    const plainroot_graph_lua_document *document) {
  return on_owner_thread(document) ? document->source.next_timeout_ms() : -1;
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_dispatch_v1(
    plainroot_graph_lua_document *document, size_t maximum_events,
    size_t *events_dispatched, uint8_t *reloaded, char *error_buffer,
    size_t error_buffer_size) {
  if (reloaded != nullptr) *reloaded = 0;
  if (document == nullptr)
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  if (!on_owner_thread(document)) return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;
  if (document->directory != nullptr) {
    if (events_dispatched != nullptr) *events_dispatched = 0;
    copy_error(error_buffer, error_buffer_size, {});
    return PLAINROOT_GRAPH_LUA_RESULT_OK;
  }

  try {
    document->candidate_ready = false;
    document->candidate_rejected = false;
    document->candidate_error.clear();
    bool did_reload = false;
    std::string error;
    const auto config_result = document->source.dispatch(
        maximum_events, events_dispatched, &did_reload, &error);
    if (config_result != PLAINROOT_CONFIG_RESULT_OK) {
      copy_error(error_buffer, error_buffer_size,
                 document->candidate_rejected &&
                         !document->candidate_error.empty()
                     ? document->candidate_error
                     : error);
      return document->candidate_rejected
                 ? PLAINROOT_GRAPH_LUA_RESULT_INVALID_SPEC
                 : PLAINROOT_GRAPH_LUA_RESULT_CONFIG_ERROR;
    }
    if (did_reload) {
      if (!document->candidate_ready) {
        copy_error(error_buffer, error_buffer_size,
                   "reloaded graph configuration was not validated");
        return PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR;
      }
      document->current = std::move(document->candidate);
      document->candidate_ready = false;
    }
    if (reloaded != nullptr) *reloaded = did_reload ? 1U : 0U;
    copy_error(error_buffer, error_buffer_size, {});
    return PLAINROOT_GRAPH_LUA_RESULT_OK;
  } catch (const std::bad_alloc &) {
    copy_error(error_buffer, error_buffer_size, "not enough memory");
    return PLAINROOT_GRAPH_LUA_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    copy_error(error_buffer, error_buffer_size,
               "unable to dispatch graph configuration updates");
    return PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR;
  }
}

uint64_t plainroot_graph_lua_document_generation_v1(
    const plainroot_graph_lua_document *document) {
  if (!on_owner_thread(document)) return 0;
  return document->directory == nullptr ? document->source.generation()
                                        : document->directory_generation;
}

uint32_t plainroot_graph_lua_document_chart_type_v1(
    const plainroot_graph_lua_document *document) {
  return on_owner_thread(document) ? document->current.chart_type : 0;
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_axis_v1(
    const plainroot_graph_lua_document *document, uint32_t axis_index,
    plainroot_graph_lua_axis_v1 *axis) {
  if (document == nullptr || axis == nullptr ||
      axis->struct_size < sizeof(plainroot_graph_lua_axis_v1) ||
      axis_index > 1)
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  if (!on_owner_thread(document)) return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;
  if (document->current.chart_type != PLAINROOT_GRAPH_LUA_CHART_CARTESIAN)
    return PLAINROOT_GRAPH_LUA_RESULT_NOT_FOUND;
  *axis = axis_index == 0 ? document->current.x_axis : document->current.y_axis;
  return PLAINROOT_GRAPH_LUA_RESULT_OK;
}

plainroot_graph_lua_result_v1
plainroot_graph_lua_document_set_axis_domain_v1(
    plainroot_graph_lua_document *document, uint32_t axis_index,
    double domain_min, double domain_max, char *error_buffer,
    size_t error_buffer_size) {
  if (document == nullptr || axis_index > 1 || !std::isfinite(domain_min) ||
      !std::isfinite(domain_max)) {
    copy_error(error_buffer, error_buffer_size,
               "a document, Cartesian axis, and finite domain are required");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }
  if (!on_owner_thread(document))
    return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;
  if (document->current.chart_type != PLAINROOT_GRAPH_LUA_CHART_CARTESIAN) {
    copy_error(error_buffer, error_buffer_size,
               "polar charts do not have Cartesian axes");
    return PLAINROOT_GRAPH_LUA_RESULT_NOT_FOUND;
  }

  auto &axis = axis_index == 0 ? document->current.x_axis
                               : document->current.y_axis;
  plainroot_graph_scale_v1 scale{sizeof(plainroot_graph_scale_v1),
                                 axis.scale_type,
                                 domain_min,
                                 domain_max,
                                 0.0,
                                 1.0};
  if (plainroot_graph_scale_validate_v1(&scale) !=
      PLAINROOT_GRAPH_RESULT_OK) {
    copy_error(error_buffer, error_buffer_size,
               "axis domain is invalid for the declared scale");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }
  axis.domain_min = domain_min;
  axis.domain_max = domain_max;
  copy_error(error_buffer, error_buffer_size, {});
  return PLAINROOT_GRAPH_LUA_RESULT_OK;
}

size_t plainroot_graph_lua_document_layer_count_v1(
    const plainroot_graph_lua_document *document) {
  return on_owner_thread(document) ? document->current.layers.size() : 0;
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_layer_v1(
    const plainroot_graph_lua_document *document, size_t layer_index,
    plainroot_graph_lua_layer_v1 *layer) {
  if (document == nullptr || layer == nullptr ||
      layer->struct_size < sizeof(plainroot_graph_lua_layer_v1))
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  if (!on_owner_thread(document)) return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;
  if (layer_index >= document->current.layers.size())
    return PLAINROOT_GRAPH_LUA_RESULT_NOT_FOUND;

  const auto &source = document->current.layers[layer_index];
  layer->type = source.type;
  layer->id_utf8 = source.id.data();
  layer->id_length = source.id.size();
  layer->data_source_utf8 =
      source.data_source.empty() ? nullptr : source.data_source.data();
  layer->data_source_length = source.data_source.size();
  layer->select_action_id_utf8 = source.select_action_id.empty()
                                     ? nullptr
                                     : source.select_action_id.data();
  layer->select_action_id_length = source.select_action_id.size();
  layer->baseline = source.baseline;
  layer->bar_width = source.bar_width;
  layer->point_radius = source.point_radius;
  layer->samples = source.samples.empty() ? nullptr : source.samples.data();
  layer->sample_count = source.samples.size();
  return PLAINROOT_GRAPH_LUA_RESULT_OK;
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_set_source_samples_v1(
    plainroot_graph_lua_document *document, const char *data_source_id_utf8,
    const plainroot_graph_lua_sample_v1 *samples, size_t sample_count,
    char *error_buffer, size_t error_buffer_size) {
  if (document == nullptr || data_source_id_utf8 == nullptr ||
      data_source_id_utf8[0] == '\0' ||
      (sample_count != 0 && samples == nullptr))
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  if (!on_owner_thread(document)) return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;
  std::size_t source_length = 0;
  while (source_length <= PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1 &&
         data_source_id_utf8[source_length] != '\0')
    ++source_length;
  const std::string_view source_id(data_source_id_utf8, source_length);
  if (source_id.size() > PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1) {
    copy_error(error_buffer, error_buffer_size,
               "data source id is too long");
    return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  }

  std::vector<std::size_t> matches;
  std::size_t new_total = 0;
  try {
    for (std::size_t index = 0; index < document->current.layers.size(); ++index) {
      const auto &layer = document->current.layers[index];
      if (layer.data_source == source_id) {
        std::string error;
        if (!plainroot::graph_lua::detail::validate_samples(
                document->current.chart_type, layer, samples, sample_count,
                &error)) {
          copy_error(error_buffer, error_buffer_size, error);
          return error.find("limit") != std::string::npos
                     ? PLAINROOT_GRAPH_LUA_RESULT_LIMIT_EXCEEDED
                     : PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
        }
        matches.push_back(index);
        new_total += sample_count;
      } else {
        new_total += layer.samples.size();
      }
    }
    if (matches.empty()) {
      copy_error(error_buffer, error_buffer_size,
                 "no layer uses this data source id");
      return PLAINROOT_GRAPH_LUA_RESULT_NOT_FOUND;
    }
    if (new_total > PLAINROOT_GRAPH_LUA_MAX_TOTAL_SAMPLES_V1) {
      copy_error(error_buffer, error_buffer_size,
                 "graph total sample limit exceeded");
      return PLAINROOT_GRAPH_LUA_RESULT_LIMIT_EXCEEDED;
    }
    std::vector<std::vector<plainroot_graph_lua_sample_v1>> replacements;
    replacements.resize(matches.size());
    for (auto &replacement : replacements) {
      if (sample_count == 0)
        replacement.clear();
      else
        replacement.assign(samples, samples + sample_count);
    }
    for (std::size_t index = 0; index < matches.size(); ++index)
      document->current.layers[matches[index]].samples =
          std::move(replacements[index]);
  } catch (const std::bad_alloc &) {
    copy_error(error_buffer, error_buffer_size, "not enough memory");
    return PLAINROOT_GRAPH_LUA_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    copy_error(error_buffer, error_buffer_size,
               "unable to replace graph source samples");
    return PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR;
  }
  copy_error(error_buffer, error_buffer_size, {});
  return PLAINROOT_GRAPH_LUA_RESULT_OK;
}

plainroot_graph_lua_result_v1 plainroot_graph_lua_document_destroy_v1(
    plainroot_graph_lua_document *document) {
  if (document == nullptr) return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
  if (!on_owner_thread(document)) return PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD;
  delete document;
  return PLAINROOT_GRAPH_LUA_RESULT_OK;
}

}  // extern "C"
