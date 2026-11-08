#include <plainroot/graph_lua/graph_lua.h>

_Static_assert(PLAINROOT_GRAPH_LUA_ABI_VERSION == 1u,
               "graph-lua ABI version is part of the C contract");
_Static_assert(sizeof(plainroot_graph_lua_sample_v1) ==
                   sizeof(plainroot_graph_sample_v1),
               "sample representation stays layout-compatible");

int main(void) {
  return plainroot_graph_lua_abi_version() ==
                 PLAINROOT_GRAPH_LUA_ABI_VERSION
             ? 0
             : 1;
}
