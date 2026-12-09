"""Keep a short history of sensors in RAM and serve it as graphs on /graphs."""

import esphome.codegen as cg
from esphome.components import sensor, web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_NAME

AUTO_LOAD = ["web_server_base"]
DEPENDENCIES = ["network", "sensor"]

CONF_INTERVAL = "interval"
CONF_SAMPLES = "samples"
CONF_PANELS = "panels"
CONF_TITLE = "title"
CONF_UNIT = "unit"
CONF_SERIES = "series"
CONF_SENSOR = "sensor"
CONF_COLOR = "color"

graph_log_ns = cg.esphome_ns.namespace("graph_log")
GraphLog = graph_log_ns.class_("GraphLog", cg.Component)

SERIES_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_SENSOR): cv.use_id(sensor.Sensor),
        cv.Required(CONF_NAME): cv.string_strict,
        cv.Required(CONF_COLOR): cv.string_strict,
    }
)

PANEL_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_TITLE): cv.string_strict,
        cv.Required(CONF_UNIT): cv.string_strict,
        cv.Required(CONF_SERIES): cv.All(cv.ensure_list(SERIES_SCHEMA), cv.Length(min=1)),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(GraphLog),
        cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
        cv.Optional(CONF_INTERVAL, default="60s"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(seconds=5)),
        ),
        cv.Optional(CONF_SAMPLES, default=1440): cv.int_range(min=2, max=2880),
        cv.Required(CONF_PANELS): cv.All(cv.ensure_list(PANEL_SCHEMA), cv.Length(min=1)),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    var = cg.new_Pvariable(config[CONF_ID], base)
    await cg.register_component(var, config)
    cg.add(var.set_sample_interval(config[CONF_INTERVAL].total_milliseconds))
    cg.add(var.set_capacity(config[CONF_SAMPLES]))
    for index, panel in enumerate(config[CONF_PANELS]):
        cg.add(var.add_panel(panel[CONF_TITLE], panel[CONF_UNIT]))
        for series in panel[CONF_SERIES]:
            source = await cg.get_variable(series[CONF_SENSOR])
            cg.add(var.add_series(index, series[CONF_NAME], series[CONF_COLOR], source))
