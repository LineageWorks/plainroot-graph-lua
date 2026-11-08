return {
  version = 1,
  chart = "cartesian",
  axes = {
    x = { scale = "linear", min = 0, max = 60 },
    y = { scale = "linear", min = 0, max = 100 },
  },
  layers = {
    {
      id = "cpu-usage",
      type = "area",
      baseline = 0,
      data_source = "system.cpu.percent",
      action_id = "system.cpu.sample.selected",
    },
  },
}
