# plainroot-graph-lua

`plainroot-graph-lua` loads declarative `*.graph.lua` documents through the
bounded `plainroot-config` loader and validates them before exposing a graph
model to a host. It depends on `plainroot-graph` for shared scale and geometry
contracts, and has no UI, Render, Vulkan, or Wayland dependency.

The host owns drawing and data access. A graph document can include static
samples or name a host-registered `data_source`; it never names a Lua function,
renderer handle, file path, or arbitrary callback. Selection actions are
opaque IDs which the host resolves against its own registered actions.

## Specification

Every document returns a table with `version = 1`, a chart type, and one or
more layers. Cartesian charts require explicit `x` and `y` axes. Axes support
`linear` and `log10` scales and finite increasing domains. Layer types are
`line`, `area`, `scatter`, and `bar` for Cartesian charts, and `pie` for polar
charts. Scatter layers require `point_radius`; bar layers require `bar_width`.

Static Cartesian samples have a positive integer `datum_id` and finite `x` and
`y`. Static polar samples have a positive integer `datum_id` and nonnegative
`value`. A sample with `valid = false` is an explicit gap. Within each layer,
datum IDs are unique. Layers have unique short ASCII `id` values. Optional
`action_id` strings are stable host action identifiers.

For live or application-owned data, provide a `data_source` identifier and no
static samples. The host looks up that identifier in its own registry and calls
`plainroot_graph_lua_document_set_source_samples_v1()` when the source changes.
The adapter copies and validates the complete replacement before publishing
it. A reload preserves source data when the layer ID, source ID, and layer type
remain the same.

Live consumers can update a Cartesian axis with
`plainroot_graph_lua_document_set_axis_domain_v1()`. The runtime range is
validated against the scale declared by the document, and invalid updates leave
the current range unchanged. A successful Lua reload restores the domains from
the replacement document until the host applies its next live range update.

```lua
return {
  version = 1,
  chart = "cartesian",
  axes = {
    x = { scale = "linear", min = -10, max = 10 },
    y = { scale = "linear", min = -2, max = 2 },
  },
  layers = {
    {
      id = "function",
      type = "line",
      action_id = "calculator.point.selected",
      samples = {
        { datum_id = 1, x = -1, y = 1 },
        { datum_id = 2, x = 0, y = 0 },
        { datum_id = 3, x = 1, y = 1 },
      },
    },
  },
}
```

The adapter caps the document at 64 layers, 65,536 samples per layer, and
131,072 samples total. Identifiers are limited to 128 ASCII bytes. Lua memory,
instruction, source, include-depth, and watcher bounds come from
`plainroot-config`. Config's restricted Lua environment reduces accidental
host access; it is not a sandbox for hostile scripts. Only load graph
configuration from trusted locations.

## Reload and ownership

Create, dispatch, read, update, and destroy a document on its creating thread.
Add `notification_fd()` to the host event loop, respect `next_timeout_ms()`,
and call `dispatch()` without reading or closing the borrowed descriptor.
Graph syntax and semantic validation run before replacement. Invalid reloads
report an error and leave the prior specification and runtime data active.
Views returned by the C API remain valid until a successful reload, a source
sample replacement for that layer, or destruction.

Bundle consumers can call `plainroot_graph_lua_document_create_at_v1()` with
an open Core directory grant and a relative source path. Graphs and their
includes stay within that directory. Keep the grant alive for the graph's
lifetime and call `plainroot_graph_lua_document_reload_at_v1()` to refresh
it explicitly. A matching graph layer keeps its compatible runtime samples
on successful reload.

The C API is versioned and uses opaque ownership. `graph_lua.hpp` supplies a
small RAII wrapper for C++ consumers.

## Build

Requires Meson, C++23, `plainroot-config >= 0.3.0`,
`plainroot-graph >= 0.1.0`, and Core 0.12.0 for the contract tests.

```sh
meson setup builddir
meson compile -C builddir
meson test -C builddir --print-errorlogs
meson install -C builddir
```

Consumers use `dependency('plainroot-graph-lua', version: '>= 0.1.0')`.

## Examples

- `examples/sine.graph.lua`: static Cartesian curve and selection action.
- `examples/pie.graph.lua`: polar pie slices.
- `examples/live-source.graph.lua`: host-bound changing sample source.

## License

Copyright © 2026 Alexei Nasra. This project is licensed under the GNU Lesser
General Public License, version 3 or any later version. See [LICENSE](LICENSE)
and [COPYING](COPYING).
