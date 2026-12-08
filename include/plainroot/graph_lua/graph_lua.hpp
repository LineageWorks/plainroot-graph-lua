/**
 * @file
 * @brief C++ ownership and value access for Lua graph documents.
 */

#pragma once

#include <plainroot/graph_lua/graph_lua.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace plainroot::graph_lua {

class Document final {
 public:
  Document() noexcept = default;
  ~Document() {
    if (handle_ != nullptr)
      (void)plainroot_graph_lua_document_destroy_v1(handle_);
  }
  Document(const Document &) = delete;
  Document &operator=(const Document &) = delete;
  Document(Document &&other) noexcept
      : handle_(std::exchange(other.handle_, nullptr)) {}
  Document &operator=(Document &&other) noexcept {
    if (this == &other) return *this;
    if (handle_ != nullptr)
      (void)plainroot_graph_lua_document_destroy_v1(handle_);
    handle_ = std::exchange(other.handle_, nullptr);
    return *this;
  }

  static bool create(std::string_view path, Document &output,
                     std::string *error = nullptr,
                     const plainroot_graph_lua_load_options_v1 *options =
                         nullptr) {
    if (output.handle_ != nullptr) {
      if (error != nullptr) *error = "output document is already initialized";
      return false;
    }
    if (path.find('\0') != std::string_view::npos) {
      if (error) *error = "graph path contains an embedded NUL";
      return false;
    }
    const std::string filename(path);
    char buffer[1024]{};
    const auto result = plainroot_graph_lua_document_create_v1(
        filename.c_str(), options, &output.handle_, buffer, sizeof(buffer));
    if (result == PLAINROOT_GRAPH_LUA_RESULT_OK) {
      if (error != nullptr) error->clear();
      return true;
    }
    if (error != nullptr)
      *error = buffer[0] == '\0' ? "graph configuration load failed" : buffer;
    return false;
  }

  bool valid() const noexcept { return handle_ != nullptr; }
  int notification_fd() const noexcept {
    return plainroot_graph_lua_document_notification_fd_v1(handle_);
  }
  std::int32_t next_timeout_ms() const noexcept {
    return plainroot_graph_lua_document_next_timeout_ms_v1(handle_);
  }
  plainroot_graph_lua_result_v1 dispatch(
      std::size_t maximum_events = 0, std::size_t *events_dispatched = nullptr,
      bool *reloaded = nullptr, std::string *error = nullptr) {
    char buffer[1024]{};
    std::uint8_t did_reload = 0;
    const auto result = plainroot_graph_lua_document_dispatch_v1(
        handle_, maximum_events, events_dispatched, &did_reload, buffer,
        sizeof(buffer));
    if (reloaded != nullptr) *reloaded = did_reload != 0;
    if (error != nullptr)
      *error = buffer[0] == '\0' ? std::string{} : std::string(buffer);
    return result;
  }
  std::uint64_t generation() const noexcept {
    return plainroot_graph_lua_document_generation_v1(handle_);
  }
  std::uint32_t chart_type() const noexcept {
    return plainroot_graph_lua_document_chart_type_v1(handle_);
  }
  bool axis(std::uint32_t index, plainroot_graph_lua_axis_v1 *output) const {
    return plainroot_graph_lua_document_axis_v1(handle_, index, output) ==
           PLAINROOT_GRAPH_LUA_RESULT_OK;
  }
  plainroot_graph_lua_result_v1 set_axis_domain(
      std::uint32_t index, double domain_min, double domain_max,
      std::string *error = nullptr) {
    char buffer[1024]{};
    const auto result = plainroot_graph_lua_document_set_axis_domain_v1(
        handle_, index, domain_min, domain_max, buffer, sizeof(buffer));
    if (error != nullptr)
      *error = buffer[0] == '\0' ? std::string{} : std::string(buffer);
    return result;
  }
  std::size_t layer_count() const noexcept {
    return plainroot_graph_lua_document_layer_count_v1(handle_);
  }
  bool layer(std::size_t index, plainroot_graph_lua_layer_v1 *output) const {
    return plainroot_graph_lua_document_layer_v1(handle_, index, output) ==
           PLAINROOT_GRAPH_LUA_RESULT_OK;
  }
  plainroot_graph_lua_result_v1 set_source_samples(
      std::string_view source_id,
      const plainroot_graph_lua_sample_v1 *samples, std::size_t sample_count,
      std::string *error = nullptr) {
    if (source_id.find('\0') != std::string_view::npos) {
      if (error) *error = "graph source identifier contains an embedded NUL";
      return PLAINROOT_GRAPH_LUA_RESULT_INVALID_ARGUMENT;
    }
    const std::string id(source_id);
    char buffer[1024]{};
    const auto result = plainroot_graph_lua_document_set_source_samples_v1(
        handle_, id.c_str(), samples, sample_count, buffer, sizeof(buffer));
    if (error != nullptr)
      *error = buffer[0] == '\0' ? std::string{} : std::string(buffer);
    return result;
  }

 private:
  plainroot_graph_lua_document *handle_ = nullptr;
};

}  // namespace plainroot::graph_lua
