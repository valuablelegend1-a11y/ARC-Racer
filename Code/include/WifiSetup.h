/*
 * Wireless Wi-Fi provisioning with a tiny captive portal.
 *
 * On first boot (or whenever the saved network cannot be reached) the ESP32
 * starts an open access point called "ARC-Racer-Setup".  Phones and laptops
 * usually open the setup page automatically; if not, browse to
 * http://192.168.4.1/.  Credentials are stored in NVS, so no serial connection
 * is needed after flashing.
 *
 * Hold both paddle shifters while powering on to force the setup portal later.
 */
#pragma once

#include "Config.h"

#if ARC_F1_TELEMETRY

#include <Arduino.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "TelemetryData.h"

class WifiSetup
{
public:
  void begin(bool forceSetup = false);
  void update();

  // Erase saved credentials and immediately restart the setup portal.
  void reset();

  // Try the saved network again without erasing it.
  void retry();

  bool connected() const { return _status.connected; }
  bool portalActive() const { return _status.portalActive; }
  const WifiStatus &status() const { return _status; }
  const char *modeText() const;

private:
  enum class Mode : uint8_t
  {
    Idle,
    Connecting,
    Connected,
    Portal
  };

  void loadCredentials();
  void saveCredentials(const String &ssid, const String &pass);
  void clearCredentials();

  void startConnect();
  void startPortal();
  void stopPortal();
  void refreshStatus();

  void setupRoutes();
  void handleRoot();
  void handleSave();
  void handleRetry();
  void handleForget();
  void handleStatus();
  void handleNotFound();

  String scanOptions();
  String htmlEscape(const String &text) const;
  String jsonEscape(const String &text) const;

  Preferences _prefs;
  WebServer _server{80};
  DNSServer _dns;

  Mode _mode = Mode::Idle;
  bool _routesReady = false;

  uint32_t _connectStartedMs = 0;
  uint32_t _portalStopAtMs = 0;
  uint32_t _restartPortalAtMs = 0;
  uint32_t _lastRefreshMs = 0;

  String _ssid;
  String _pass;
  WifiStatus _status;
};

#endif // ARC_F1_TELEMETRY
