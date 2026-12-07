project(
  'plainroot-graph-lua',
  ['c', 'cpp'],
  version: '0.2.0',
  license: 'LGPL-3.0-or-later',
  license_files: ['LICENSE', 'COPYING'],
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'c_std=c11',
    'cpp_std=c++23',
    'default_library=shared',
  ],
)

config_dep = dependency('plainroot-config', version: '>= 0.3.0')
graph_dep = dependency('plainroot-graph', version: '>= 0.1.0')
core_dep = dependency('plainroot-core', version: '>= 0.12.0')

graph_lua_library = library(
  'plainroot-graph-lua',
  ['src/spec.cpp', 'src/graph_lua.cpp'],
  dependencies: [config_dep, graph_dep],
  include_directories: include_directories('include', 'src'),
  cpp_args: ['-DPLAINROOT_GRAPH_LUA_BUILD', '-fvisibility-inlines-hidden'],
  version: meson.project_version(),
  soversion: '0',
  gnu_symbol_visibility: 'hidden',
  install: true,
)

install_headers(
  'include/plainroot/graph_lua/graph_lua.h',
  'include/plainroot/graph_lua/graph_lua.hpp',
  subdir: 'plainroot/graph_lua',
)

install_data(
  'examples/sine.graph.lua',
  'examples/pie.graph.lua',
  'examples/live-source.graph.lua',
  install_dir: get_option('datadir') / 'plainroot-graph-lua' / 'examples',
)

contract_tests = executable(
  'plainroot-graph-lua-contract-tests',
  'tests/contract_test.cpp',
  dependencies: [config_dep, graph_dep, core_dep],
  link_with: graph_lua_library,
  include_directories: include_directories('include'),
  cpp_args: ['-DPLAINROOT_GRAPH_LUA_SOURCE_DIR="' + meson.current_source_dir() + '"'],
  build_by_default: get_option('build_tests'),
)
test('graph-lua specification, data binding, and transactional reload',
     contract_tests, timeout: 15)

c_api_test = executable(
  'plainroot-graph-lua-c-api-test',
  'tests/c_api_test.c',
  dependencies: [config_dep, graph_dep],
  link_with: graph_lua_library,
  include_directories: include_directories('include'),
  build_by_default: get_option('build_tests'),
)
test('graph-lua versioned C ABI', c_api_test)

pkg = import('pkgconfig')
pkg.generate(
  graph_lua_library,
  name: 'plainroot-graph-lua',
  description: 'Bounded Lua graph specifications for PlainrootDE',
  version: meson.project_version(),
  subdirs: '.',
  requires: ['plainroot-graph >= 0.1.0', 'plainroot-config >= 0.3.0'],
)
