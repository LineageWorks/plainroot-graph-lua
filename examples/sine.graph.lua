return {
  version = 1,
  chart = "cartesian",
  axes = {
    x = { scale = "linear", min = -6.28, max = 6.28 },
    y = { scale = "linear", min = -1.25, max = 1.25 },
  },
  layers = {
    {
      id = "sine",
      type = "line",
      action_id = "graph.point.selected",
      samples = {
        { datum_id = 1, x = -6.28, y = 0.003 },
        { datum_id = 2, x = -3.14, y = -0.002 },
        { datum_id = 3, x = 0, y = 0 },
        { datum_id = 4, x = 3.14, y = 0.002 },
        { datum_id = 5, x = 6.28, y = -0.003 },
      },
    },
  },
}
