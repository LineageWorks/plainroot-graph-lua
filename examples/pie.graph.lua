return {
  version = 1,
  chart = "polar",
  layers = {
    {
      id = "storage-usage",
      type = "pie",
      action_id = "storage.partition.selected",
      samples = {
        { datum_id = 1, value = 38 },
        { datum_id = 2, value = 27 },
        { datum_id = 3, value = 35 },
      },
    },
  },
}
