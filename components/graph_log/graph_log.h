#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "esphome/components/sensor/sensor.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include "page.h"

namespace esphome::graph_log {

// Ring buffer of sensor values, stored as tenths in int16 (2 bytes per value).
class GraphLog final : public AsyncWebHandler, public Component {
 public:
  explicit GraphLog(web_server_base::WebServerBase *base) : base_(base) {}

  void set_sample_interval(uint32_t interval_ms) { this->interval_ms_ = interval_ms; }
  void set_capacity(uint16_t capacity) { this->capacity_ = capacity; }
  void add_panel(const char *title, const char *unit) { this->panels_.push_back({title, unit}); }
  void add_series(uint8_t panel, const char *name, const char *color, sensor::Sensor *source) {
    this->series_.push_back({panel, name, color, source});
  }

  void setup() override {
    this->data_.assign(size_t(this->capacity_) * this->series_.size(), MISSING);
    this->base_->init();
    this->base_->add_handler(this);
    this->set_interval(this->interval_ms_, [this]() { this->sample_(); });
  }
  // Just before web_server (WIFI - 1), so this handler gets first say on "/".
  float get_setup_priority() const override { return setup_priority::WIFI - 0.5f; }
  void dump_config() override {
    ESP_LOGCONFIG("graph_log", "Graph log: %u series, %u samples every %u s, %u bytes", (unsigned) this->series_.size(),
                  this->capacity_, (unsigned) (this->interval_ms_ / 1000), (unsigned) (this->data_.size() * 2));
  }

  bool canHandle(AsyncWebServerRequest *request) const override {
    if (request->method() != HTTP_GET)
      return false;
    char buffer[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto url = request->url_to(buffer);
    // "/?app=1" falls through to the built-in page, which the home page loads.
    if (url == "/")
      return !request->hasArg("app");
    return url == "/graphs" || url == "/graphs/meta" || url == "/graphs/data";
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    char buffer[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto url = request->url_to(buffer);
    if (url == "/") {
      request->send(request->beginResponse(200, "text/html; charset=utf-8", reinterpret_cast<const uint8_t *>(HOME),
                                           sizeof(HOME) - 1));
      return;
    }
    if (url == "/graphs") {
      request->send(request->beginResponse(200, "text/html; charset=utf-8",
                                           reinterpret_cast<const uint8_t *>(PAGE), sizeof(PAGE) - 1));
      return;
    }
    const std::string body = url == "/graphs/meta" ? this->meta_json_() : this->data_json_(request->arg("s"));
    request->send(request->beginResponse(200, "application/json", body));
  }

 protected:
  static constexpr int16_t MISSING = INT16_MIN;
  struct Panel {
    const char *title;
    const char *unit;
  };
  struct Series {
    uint8_t panel;
    const char *name;
    const char *color;
    sensor::Sensor *source;
  };

  void sample_() {
    LockGuard guard(this->lock_);
    const size_t width = this->series_.size();
    for (size_t i = 0; i < width; i++) {
      auto *source = this->series_[i].source;
      int16_t stored = MISSING;
      if (source->has_state() && std::isfinite(source->state))
        stored = int16_t(clamp(std::round(source->state * 10.0f), -32000.0f, 32000.0f));
      this->data_[size_t(this->head_) * width + i] = stored;
    }
    this->head_ = (this->head_ + 1) % this->capacity_;
    if (this->count_ < this->capacity_)
      this->count_++;
    this->last_sample_ms_ = millis();
  }

  static void append_string_(std::string &out, const char *text) {
    out += '"';
    for (; *text != '\0'; text++) {
      if (*text == '"' || *text == '\\')
        out += '\\';
      out += *text;
    }
    out += '"';
  }

  std::string meta_json_() {
    LockGuard guard(this->lock_);
    std::string out = "{\"interval\":" + std::to_string(this->interval_ms_ / 1000);
    out += ",\"age\":" + std::to_string(this->count_ == 0 ? 0 : (millis() - this->last_sample_ms_) / 1000);
    out += ",\"capacity\":" + std::to_string(this->capacity_);
    out += ",\"panels\":[";
    for (size_t i = 0; i < this->panels_.size(); i++) {
      out += i == 0 ? "{\"title\":" : ",{\"title\":";
      append_string_(out, this->panels_[i].title);
      out += ",\"unit\":";
      append_string_(out, this->panels_[i].unit);
      out += '}';
    }
    out += "],\"series\":[";
    for (size_t i = 0; i < this->series_.size(); i++) {
      out += i == 0 ? "{\"panel\":" : ",{\"panel\":";
      out += std::to_string(this->series_[i].panel);
      out += ",\"name\":";
      append_string_(out, this->series_[i].name);
      out += ",\"color\":";
      append_string_(out, this->series_[i].color);
      out += '}';
    }
    out += "]}";
    return out;
  }

  // One series per request keeps each response small. Oldest value first, in tenths.
  std::string data_json_(const std::string &argument) {
    const size_t index = std::strtoul(argument.c_str(), nullptr, 10);
    std::string out = "[";
    LockGuard guard(this->lock_);
    const size_t width = this->series_.size();
    if (index < width) {
      out.reserve(size_t(this->count_) * 7 + 2);
      const size_t start = (this->head_ + this->capacity_ - this->count_) % this->capacity_;
      for (size_t i = 0; i < this->count_; i++) {
        const int16_t value = this->data_[((start + i) % this->capacity_) * width + index];
        if (i != 0)
          out += ',';
        if (value == MISSING) {
          out += "null";
        } else {
          out += std::to_string(value);
        }
      }
    }
    out += ']';
    return out;
  }

  web_server_base::WebServerBase *base_;
  std::vector<Panel> panels_;
  std::vector<Series> series_;
  std::vector<int16_t> data_;
  Mutex lock_;
  uint32_t interval_ms_{60000};
  uint32_t last_sample_ms_{0};
  uint16_t capacity_{1440};
  uint16_t head_{0};
  uint16_t count_{0};
};

}  // namespace esphome::graph_log
