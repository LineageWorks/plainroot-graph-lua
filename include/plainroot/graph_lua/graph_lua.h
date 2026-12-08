/**
 * @file
 * @brief Loading and inspecting declarative Lua graph documents and their data bindings.
 */

#ifndef PLAINROOT_GRAPH_LUA_GRAPH_LUA_H
#define PLAINROOT_GRAPH_LUA_GRAPH_LUA_H

#include <plainroot/config/config.h>
#include <plainroot/graph/graph.h>

#include <stddef.h>
#include <stdint.h>

#if defined _WIN32 || defined __CYGWIN__
#  ifdef PLAINROOT_GRAPH_LUA_BUILD
#    define PLAINROOT_GRAPH_LUA_API __declspec(dllexport)
#  else
#    define PLAINROOT_GRAPH_LUA_API __declspec(dllimport)
#  endif
#elif defined __GNUC__
#  define PLAINROOT_GRAPH_LUA_API __attribute__((visibility("default")))
#else
#  define PLAINROOT_GRAPH_LUA_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PLAINROOT_GRAPH_LUA_ABI_VERSION 1u
#define PLAINROOT_GRAPH_LUA_MAX_LAYERS_V1 PLAINROOT_GRAPH_MAX_LAYERS_V1
#define PLAINROOT_GRAPH_LUA_MAX_SAMPLES_PER_LAYER_V1 \
  PLAINROOT_GRAPH_MAX_SAMPLES_PER_LAYER_V1
#define PLAINROOT_GRAPH_LUA_MAX_TOTAL_SAMPLES_V1 \
  PLAINROOT_GRAPH_MAX_TOTAL_SAMPLES_V1
#define PLAINROOT_GRAPH_LUA_MAX_ID_BYTES_V1 128u

typedef struct plainroot_graph_lua_document plainroot_graph_lua_document;

typedef enum plainroot_graph_lua_result_v1 {
  PLAINROOT_GRAPH_LUA_RESULT_OK = 0,
  PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT = 1,
  PLAINROOT_GRAPH_LUA_RESULT_CONFIG_ERROR = 2,
  PLAINROOT_GRAPH_LUA_RESULT_INVALID_SPEC = 3,
  PLAINROOT_GRAPH_LUA_RESULT_LIMIT_EXCEEDED = 4,
  PLAINROOT_GRAPH_LUA_RESULT_NOT_FOUND = 5,
  PLAINROOT_GRAPH_LUA_RESULT_WRONG_THREAD = 6,
  PLAINROOT_GRAPH_LUA_RESULT_OUT_OF_MEMORY = 7,
  PLAINROOT_GRAPH_LUA_RESULT_INTERNAL_ERROR = 8,
} plainroot_graph_lua_result_v1;

typedef enum plainroot_graph_lua_chart_type_v1 {
  PLAINROOT_GRAPH_LUA_CHART_CARTESIAN = 1,
  PLAINROOT_GRAPH_LUA_CHART_POLAR = 2,
} plainroot_graph_lua_chart_type_v1;

typedef enum plainroot_graph_lua_layer_type_v1 {
  PLAINROOT_GRAPH_LUA_LAYER_LINE = PLAINROOT_GRAPH_LAYER_LINE,
  PLAINROOT_GRAPH_LUA_LAYER_AREA = PLAINROOT_GRAPH_LAYER_AREA,
  PLAINROOT_GRAPH_LUA_LAYER_SCATTER = PLAINROOT_GRAPH_LAYER_SCATTER,
  PLAINROOT_GRAPH_LUA_LAYER_BAR = PLAINROOT_GRAPH_LAYER_BAR,
  PLAINROOT_GRAPH_LUA_LAYER_PIE = 5,
} plainroot_graph_lua_layer_type_v1;

typedef struct plainroot_graph_lua_load_options_v1 {
  uint32_t struct_size;
  uint32_t debounce_milliseconds;
  const plainroot_config_load_options_v1 *config_options;
} plainroot_graph_lua_load_options_v1;

typedef struct plainroot_graph_lua_axis_v1 {
  uint32_t struct_size;
  uint32_t scale_type;
  double domain_min;
  double domain_max;
} plainroot_graph_lua_axis_v1;

/** Sample and layer strings are borrowed. Their lifetime ends after a
 * successful reload, a source-sample replacement for that layer, or document
 * destruction. For a polar chart, `y` contains the positive slice value and
 * `x` is the slice's zero-based position. */
typedef plainroot_graph_sample_v1 plainroot_graph_lua_sample_v1;

typedef struct plainroot_graph_lua_layer_v1 {
  uint32_t struct_size;
  uint32_t type;
  const char *id_utf8;
  size_t id_length;
  const char *data_source_utf8;
  size_t data_source_length;
  const char *select_action_id_utf8;
  size_t select_action_id_length;
  double baseline;
  double bar_width;
  double point_radius;
  const plainroot_graph_lua_sample_v1 *samples;
  size_t sample_count;
} plainroot_graph_lua_layer_v1;

PLAINROOT_GRAPH_LUA_API uint32_t plainroot_graph_lua_abi_version(void);

/** Loads and validates one bounded .graph.lua document and watches its source
 * and includes. The caller dispatches watcher events on the creating thread.
 * Config's restricted Lua environment is for trusted configuration, not
 * hostile scripts. */
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_create_v1(
    const char *path_utf8,
    const plainroot_graph_lua_load_options_v1 *options,
    plainroot_graph_lua_document **output, char *error_buffer,
    size_t error_buffer_size);

/** Loads a graph and its includes beneath an open directory. Keep the root
 * alive until the document is destroyed. Reloads are explicit in this mode.
 * The notification fd and timeout return -1. */
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_create_at_v1(
    const struct plainroot_core_fs_root *root, const char *relative_path_utf8,
    const plainroot_config_load_options_v1 *options,
    plainroot_graph_lua_document **output, char *error_buffer,
    size_t error_buffer_size);

/** Reload a directory-scoped graph on its creating thread. Compatible live
 * samples survive successful reloads. Failed candidates leave the graph and
 * its generation unchanged. */
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_reload_at_v1(
    plainroot_graph_lua_document *document, char *error_buffer,
    size_t error_buffer_size);

PLAINROOT_GRAPH_LUA_API int
plainroot_graph_lua_document_notification_fd_v1(
    const plainroot_graph_lua_document *document);
PLAINROOT_GRAPH_LUA_API int32_t
plainroot_graph_lua_document_next_timeout_ms_v1(
    const plainroot_graph_lua_document *document);
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_dispatch_v1(
    plainroot_graph_lua_document *document, size_t maximum_events,
    size_t *events_dispatched, uint8_t *reloaded, char *error_buffer,
    size_t error_buffer_size);
PLAINROOT_GRAPH_LUA_API uint64_t
plainroot_graph_lua_document_generation_v1(
    const plainroot_graph_lua_document *document);
PLAINROOT_GRAPH_LUA_API uint32_t
plainroot_graph_lua_document_chart_type_v1(
    const plainroot_graph_lua_document *document);
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_axis_v1(
    const plainroot_graph_lua_document *document, uint32_t axis_index,
    plainroot_graph_lua_axis_v1 *axis);
/** Updates a Cartesian axis domain for live data. The scale type remains the
 * one declared by the graph document. Invalid ranges leave the axis unchanged.
 * Calls are restricted to the creating thread. */
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_set_axis_domain_v1(
    plainroot_graph_lua_document *document, uint32_t axis_index,
    double domain_min, double domain_max, char *error_buffer,
    size_t error_buffer_size);
PLAINROOT_GRAPH_LUA_API size_t
plainroot_graph_lua_document_layer_count_v1(
    const plainroot_graph_lua_document *document);
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_layer_v1(
    const plainroot_graph_lua_document *document, size_t layer_index,
    plainroot_graph_lua_layer_v1 *layer);

/** Replaces the data for every layer bound to `data_source_id`. Input is copied
 * after validating the complete replacement; failure leaves all layer data
 * unchanged. Calls are restricted to the creating thread. */
PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_set_source_samples_v1(
    plainroot_graph_lua_document *document, const char *data_source_id_utf8,
    const plainroot_graph_lua_sample_v1 *samples, size_t sample_count,
    char *error_buffer, size_t error_buffer_size);

PLAINROOT_GRAPH_LUA_API plainroot_graph_lua_result_v1
plainroot_graph_lua_document_destroy_v1(
    plainroot_graph_lua_document *document);

#ifdef __cplusplus
}
#endif

#endif
