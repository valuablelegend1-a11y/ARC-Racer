#include "WifiSetup.h"

#if ARC_F1_TELEMETRY

#include <pgmspace.h>

namespace
{
constexpr const char *NVS_NAMESPACE = "arcwifi";

const char PAGE_HEAD[] PROGMEM = R"rawliteral(
<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ARC-Racer Wi-Fi</title><style>
:root{color-scheme:dark}
*{box-sizing:border-box}
body{margin:0;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:#0b1020;color:#e8ecff}
main{max-width:560px;margin:0 auto;padding:24px 18px 40px}
h1{font-size:1.5rem;margin:0 0 4px}
.sub{color:#98a4c7;margin:0 0 22px;font-size:.95rem}
.card{background:#151d36;border:1px solid #25305a;border-radius:14px;padding:18px}
label{display:block;font-size:.85rem;color:#aab6d8;margin:14px 0 6px}
input{width:100%;padding:12px 13px;border-radius:10px;border:1px solid #33406e;background:#0d1428;color:#fff;font-size:1rem}
button{width:100%;margin-top:20px;padding:13px;border:0;border-radius:10px;background:#4f7cff;color:#fff;font-size:1rem;font-weight:600}
button:active{background:#3b63d6}
.row{display:flex;gap:10px;flex-wrap:wrap;margin-top:18px}
.row a{flex:1;min-width:120px;text-align:center;padding:10px 12px;border-radius:10px;background:#1b2545;color:#bcd0ff;text-decoration:none;font-size:.9rem}
.hint{color:#8793b5;font-size:.82rem;line-height:1.45;margin:16px 0 0}
.ok{color:#7ee2a8}.bad{color:#ff9b9b}
a{color:#8fb1ff}
</style></head><body><main>
)rawliteral";

const char PAGE_FOOT[] PROGMEM = R"rawliteral(
</main></body></html>
)rawliteral";
} // namespace

void WifiSetup::begin(bool forceSetup)
{
  _prefs.begin(NVS_NAMESPACE, false);

  // We keep our own credentials in NVS instead of letting the ESP32 core store
  // a second copy.
  WiFi.persistent(false);

  loadCredentials();

  Serial.printf("Wi-Fi: credentials %s\n", _ssid.isEmpty() ? "not configured" : "found");

  if (forceSetup || _ssid.isEmpty())
    startPortal();
  else
    startConnect();

  refreshStatus();
}

void WifiSetup::update()
{
  const uint32_t now = millis();

  if (_restartPortalAtMs != 0 && (int32_t)(now - _restartPortalAtMs) >= 0)
  {
    _restartPortalAtMs = 0;
    stopPortal();
    startPortal();
  }

  if (_status.portalActive)
  {
    _dns.processNextRequest();
    _server.handleClient();
  }

  // Polling the radio is not free; refresh a few times per second instead of
  // on every 1 ms main-loop iteration.  State changes call refreshStatus()
  // directly so the LCD and console see them immediately.
  if ((uint32_t)(now - _lastRefreshMs) >= 200)
  {
    _lastRefreshMs = now;
    refreshStatus();
  }

  if (_mode == Mode::Connecting)
  {
    if (_status.connected)
    {
      _mode = Mode::Connected;
      _status.connecting = false;
      Serial.printf("Wi-Fi: connected to \"%s\"  IP=%s  RSSI=%d dBm\n",
                    _status.ssid, _status.ip, (int)_status.rssi);
      if (_status.portalActive)
        _portalStopAtMs = now + F1_WIFI_PORTAL_LINGER_MS;
    }
    else if ((uint32_t)(now - _connectStartedMs) >= F1_WIFI_CONNECT_TIMEOUT_MS)
    {
      if (_status.portalActive)
      {
        _mode = Mode::Portal;
        _status.connecting = false;
        Serial.println("Wi-Fi: connection failed; setup portal still available");
      }
      else
      {
        Serial.println("Wi-Fi: connection failed; starting setup portal");
        startPortal();
      }
    }
  }
  else if (_mode == Mode::Connected)
  {
    if (!_status.connected)
    {
      _mode = Mode::Connecting;
      _status.connecting = true;
      _connectStartedMs = now;
      Serial.println("Wi-Fi: link lost; reconnecting");
    }
  }
  else if (_mode == Mode::Portal && _status.connected && _portalStopAtMs == 0)
  {
    // Defensive: if the station connected while the portal was open, keep the
    // portal briefly so the user can read the result, then shut it down.
    _portalStopAtMs = now + F1_WIFI_PORTAL_LINGER_MS;
  }

  if (_portalStopAtMs != 0 && (int32_t)(now - _portalStopAtMs) >= 0)
  {
    _portalStopAtMs = 0;
    if (_status.connected)
      stopPortal();
  }
}

void WifiSetup::reset()
{
  clearCredentials();
  _ssid = "";
  _pass = "";

  WiFi.disconnect(true, true);
  stopPortal();
  _mode = Mode::Idle;

  startPortal();
  refreshStatus();
  Serial.println("Wi-Fi: credentials cleared; setup portal restarted");
}

void WifiSetup::retry()
{
  if (_ssid.isEmpty())
  {
    startPortal();
    refreshStatus();
    return;
  }

  Serial.printf("Wi-Fi: retrying \"%s\"\n", _ssid.c_str());
  startConnect();
  refreshStatus();
}

const char *WifiSetup::modeText() const
{
  switch (_mode)
  {
  case Mode::Connecting:
    return "connecting";
  case Mode::Connected:
    return "connected";
  case Mode::Portal:
    return "setup portal";
  default:
    return "idle";
  }
}

void WifiSetup::loadCredentials()
{
  _ssid = _prefs.getString("ssid", "");
  _pass = _prefs.getString("pass", "");

  _ssid.trim();
  if (_ssid.length() > 32)
    _ssid = _ssid.substring(0, 32);
  if (_pass.length() > 64)
    _pass = _pass.substring(0, 64);
}

void WifiSetup::saveCredentials(const String &ssid, const String &pass)
{
  _prefs.putString("ssid", ssid);
  _prefs.putString("pass", pass);
}

void WifiSetup::clearCredentials()
{
  _prefs.remove("ssid");
  _prefs.remove("pass");
}

void WifiSetup::startConnect()
{
  if (_ssid.isEmpty())
  {
    startPortal();
    return;
  }

  if (!_status.portalActive)
    WiFi.mode(WIFI_STA);

  WiFi.setHostname(F1_WIFI_HOSTNAME);
  WiFi.setSleep(false);
  WiFi.begin(_ssid.c_str(), _pass.c_str());

  _mode = Mode::Connecting;
  _connectStartedMs = millis();
  _portalStopAtMs = 0;
  _status.connecting = true;
  _status.connected = false;

  Serial.printf("Wi-Fi: connecting to \"%s\"\n", _ssid.c_str());
}

void WifiSetup::startPortal()
{
  if (!_status.portalActive)
  {
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.setHostname(F1_WIFI_HOSTNAME);

    const bool apStarted = WiFi.softAP(F1_WIFI_AP_SSID);
    const IPAddress apIp = WiFi.softAPIP();
    snprintf(_status.apIp, sizeof(_status.apIp), "%s", apIp.toString().c_str());

    _dns.start(53, "*", apIp);

    if (!_routesReady)
    {
      setupRoutes();
      _routesReady = true;
    }
    _server.begin();

    _status.portalActive = true;
    _portalStopAtMs = 0;

    Serial.printf("Wi-Fi: setup AP \"%s\" at http://%s/ %s\n",
                  F1_WIFI_AP_SSID, _status.apIp, apStarted ? "" : "(softAP failed)");
    Serial.println("Wi-Fi: connect to that network to choose your Wi-Fi and password");
  }

  _mode = Mode::Portal;
  _status.connecting = false;
  _status.connected = false;
}

void WifiSetup::stopPortal()
{
  if (!_status.portalActive)
    return;

  _dns.stop();
  _server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);

  _status.portalActive = false;
  _status.apIp[0] = '\0';
  _portalStopAtMs = 0;

  Serial.println("Wi-Fi: setup AP closed");
}

void WifiSetup::refreshStatus()
{
  _status.hasCredentials = _ssid.length() > 0;
  _status.connected = (WiFi.status() == WL_CONNECTED);
  _status.connecting = (_mode == Mode::Connecting);

  if (_status.connected)
  {
    snprintf(_status.ip, sizeof(_status.ip), "%s", WiFi.localIP().toString().c_str());
    snprintf(_status.ssid, sizeof(_status.ssid), "%s", WiFi.SSID().c_str());
    _status.rssi = (int16_t)WiFi.RSSI();
  }
  else
  {
    _status.ip[0] = '\0';
    snprintf(_status.ssid, sizeof(_status.ssid), "%s", _ssid.c_str());
    _status.rssi = 0;
  }

  if (_status.portalActive)
    snprintf(_status.apIp, sizeof(_status.apIp), "%s", WiFi.softAPIP().toString().c_str());
}

void WifiSetup::setupRoutes()
{
  _server.on("/", HTTP_GET, [this]()
             { handleRoot(); });
  _server.on("/save", HTTP_POST, [this]()
             { handleSave(); });
  _server.on("/retry", HTTP_GET, [this]()
             { handleRetry(); });
  _server.on("/forget", HTTP_GET, [this]()
             { handleForget(); });
  _server.on("/status", HTTP_GET, [this]()
             { handleStatus(); });
  _server.onNotFound([this]()
                     { handleNotFound(); });
}

void WifiSetup::handleRoot()
{
  String html;
  html.reserve(4600);
  html += FPSTR(PAGE_HEAD);

  html += F("<h1>ARC-Racer Wi-Fi Setup</h1>");
  html += F("<p class=\"sub\">Connect the wheel to your 2.4 GHz Wi-Fi network.</p>");

  if (!_ssid.isEmpty())
  {
    html += F("<div class=\"card\"><p>Saved network: <b>");
    html += htmlEscape(_ssid);
    html += F("</b></p><div class=\"row\"><a href=\"/retry\">Retry saved network</a>"
              "<a href=\"/forget\">Forget Wi-Fi</a></div></div>");
  }

  html += F("<div class=\"card\" style=\"margin-top:16px\"><form method=\"post\" action=\"/save\">");
  html += F("<label for=\"ssid\">Wi-Fi network</label>");
  html += F("<input id=\"ssid\" name=\"ssid\" list=\"nets\" maxlength=\"32\" required "
            "autocapitalize=\"none\" autocomplete=\"off\" placeholder=\"Choose or type a network\" value=\"");
  html += htmlEscape(_ssid);
  html += F("\"><datalist id=\"nets\">");
  html += scanOptions();
  html += F("</datalist>");
  html += F("<label for=\"pass\">Password</label>");
  html += F("<input id=\"pass\" name=\"pass\" type=\"password\" maxlength=\"64\" "
            "autocomplete=\"current-password\" placeholder=\"Leave empty for an open network\">");
  html += F("<button type=\"submit\">Save and connect</button></form></div>");

  html += F("<p class=\"hint\">The ESP32 supports <b>2.4 GHz</b> Wi-Fi only. "
            "This setup network is open only while the wheel is not connected. "
            "If the saved network cannot be reached, the setup portal starts again automatically.</p>");

  html += F("<p class=\"hint\">Setup AP: <b>");
  html += F1_WIFI_AP_SSID;
  html += F("</b> &middot; address <b>http://");
  html += (_status.apIp[0] != '\0') ? _status.apIp : "192.168.4.1";
  html += F("/</b></p>");

  html += F("<div class=\"row\"><a href=\"/status\">Status</a>"
            "<a href=\"/forget\">Forget saved Wi-Fi</a></div>");
  html += FPSTR(PAGE_FOOT);

  _server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  _server.send(200, "text/html", html);
}

void WifiSetup::handleSave()
{
  if (!_server.hasArg("ssid"))
  {
    _server.send(400, "text/plain", "Missing network name");
    return;
  }

  String ssid = _server.arg("ssid");
  String pass = _server.arg("pass");
  ssid.trim();

  if (ssid.isEmpty() || ssid.length() > 32)
  {
    _server.send(400, "text/plain", "Network name must be 1-32 characters");
    return;
  }
  if (pass.length() > 64)
  {
    _server.send(400, "text/plain", "Password is too long");
    return;
  }

  saveCredentials(ssid, pass);
  _ssid = ssid;
  _pass = pass;
  startConnect();
  refreshStatus();

  String html;
  html.reserve(2200);
  html += FPSTR(PAGE_HEAD);
  html += F("<h1>Saved</h1><div class=\"card\"><p id=\"msg\">Connecting to <b>");
  html += htmlEscape(ssid);
  html += F("</b>&hellip;</p><p class=\"hint\">The wheel is joining your network. "
            "If it succeeds, this setup network will disappear in a few seconds. "
            "You can close this page when it does.</p></div>");
  html += F("<script>(function(){var n=0,m=document.getElementById('msg');"
            "function c(){fetch('/status',{cache:'no-store'}).then(function(r){return r.json();})"
            ".then(function(j){if(j.connected){m.className='ok';"
            "m.textContent='Connected to '+j.ssid+' - IP '+j.ip+'. You can close this page.';return;}"
            "if(++n<8)setTimeout(c,2000);}).catch(function(){if(++n<8)setTimeout(c,2000);});}"
            "setTimeout(c,2000);})();</script>");
  html += FPSTR(PAGE_FOOT);

  _server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  _server.send(200, "text/html", html);
}

void WifiSetup::handleRetry()
{
  retry();
  _server.sendHeader("Location", "/", true);
  _server.send(303, "text/plain", "");
}

void WifiSetup::handleForget()
{
  clearCredentials();
  _ssid = "";
  _pass = "";
  WiFi.disconnect(true, true);
  _restartPortalAtMs = millis() + 500;

  String html;
  html.reserve(1400);
  html += FPSTR(PAGE_HEAD);
  html += F("<h1>Wi-Fi forgotten</h1><div class=\"card\"><p>The saved network has been erased. "
            "The setup portal is restarting&hellip;</p><p class=\"hint\">This page will reload in a moment.</p>"
            "</div><meta http-equiv=\"refresh\" content=\"2;url=/\">");
  html += FPSTR(PAGE_FOOT);

  _server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  _server.send(200, "text/html", html);
}

void WifiSetup::handleStatus()
{
  String json;
  json.reserve(260);
  json += F("{\"connected\":");
  json += _status.connected ? F("true") : F("false");
  json += F(",\"connecting\":");
  json += _status.connecting ? F("true") : F("false");
  json += F(",\"portal\":");
  json += _status.portalActive ? F("true") : F("false");
  json += F(",\"ssid\":\"");
  json += jsonEscape(_status.ssid);
  json += F("\",\"ip\":\"");
  json += jsonEscape(_status.ip);
  json += F("\",\"apIp\":\"");
  json += jsonEscape(_status.apIp);
  json += F("\",\"rssi\":");
  json += String(_status.rssi);
  json += F("}");

  _server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  _server.send(200, "application/json", json);
}

void WifiSetup::handleNotFound()
{
  String location = F("http://");
  location += WiFi.softAPIP().toString();
  location += F("/");
  _server.sendHeader("Location", location, true);
  _server.send(302, "text/plain", "");
}

String WifiSetup::scanOptions()
{
  String options;
  options.reserve(900);

  const int count = WiFi.scanNetworks();
  if (count > 0)
  {
    for (int i = 0; i < count; ++i)
    {
      String ssid = WiFi.SSID(i);
      if (ssid.isEmpty())
        continue;
      if (ssid.length() > 32)
        ssid = ssid.substring(0, 32);

      options += F("<option value=\"");
      options += htmlEscape(ssid);
      options += F("\">");
      options += String((int)WiFi.RSSI(i));
      options += F(" dBm");
      if (WiFi.encryptionType(i) == WIFI_AUTH_OPEN)
        options += F(" (open)");
      options += F("</option>");
    }
  }
  WiFi.scanDelete();

  return options;
}

String WifiSetup::htmlEscape(const String &text) const
{
  String out;
  out.reserve(text.length() + 8);

  for (size_t i = 0; i < text.length(); ++i)
  {
    const char c = text[i];
    switch (c)
    {
    case '&':
      out += F("&amp;");
      break;
    case '<':
      out += F("&lt;");
      break;
    case '>':
      out += F("&gt;");
      break;
    case '"':
      out += F("&quot;");
      break;
    case '\'':
      out += F("&#39;");
      break;
    default:
      out += c;
      break;
    }
  }
  return out;
}

String WifiSetup::jsonEscape(const String &text) const
{
  String out;
  out.reserve(text.length() + 8);

  for (size_t i = 0; i < text.length(); ++i)
  {
    const uint8_t c = (uint8_t)text[i];
    if (c == '"' || c == '\\')
    {
      out += '\\';
      out += (char)c;
    }
    else if (c < 0x20)
    {
      char buffer[7];
      snprintf(buffer, sizeof(buffer), "\\u%04x", (unsigned)c);
      out += buffer;
    }
    else
    {
      out += (char)c;
    }
  }
  return out;
}

#endif // ARC_F1_TELEMETRY
