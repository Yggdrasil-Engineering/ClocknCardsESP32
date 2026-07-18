#include "WiFiNetworkManager.h"

#include <Arduino.h>
#include <string.h>
#include "SerialLog.h"

static const char kPingMsg[] = "{\"t\":\"ping\"}";
static const char kPongMsg[] = "{\"t\":\"pong\"}";
static constexpr uint16_t kPingLen = sizeof(kPingMsg) - 1;
static constexpr uint16_t kPongLen = sizeof(kPongMsg) - 1;

static bool isPing(const char* json, uint16_t len) {
  return len == kPingLen && memcmp(json, kPingMsg, kPingLen) == 0;
}

static bool isPong(const char* json, uint16_t len) {
  return len == kPongLen && memcmp(json, kPongMsg, kPongLen) == 0;
}

static const char kAutoPassword[] = "clockncards";

void WiFiNetworkManager::generateSSID() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(_ssid, sizeof(_ssid), "ClocknCards-%02X%02X", mac[4], mac[5]);
}

bool WiFiNetworkManager::startHost() {
  stop();

  WiFi.mode(WIFI_AP);
  generateSSID();

  if (!WiFi.softAP(_ssid, kAutoPassword)) {
    CB_SERIAL_PRINTLN_P("[NET] Failed to start AP");
    _state = NetState::Idle;
    return false;
  }

  delay(300);
  IPAddress ip = WiFi.softAPIP();
  snprintf(_ipStr, sizeof(_ipStr), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);

  _server.begin();
  _role = NetRole::Host;
  _state = NetState::HostListening;
  _lastPingSent = millis();

  for (uint8_t i = 0; i < kMaxClients; i++) {
    _clientActive[i] = false;
    _clientBufs[i].reset();
    _clientLastSeen[i] = 0;
  }

  CB_SERIAL_PRINT("[NET] Host AP: ");
  CB_SERIAL_PRINT(_ssid);
  CB_SERIAL_PRINT("  IP: ");
  CB_SERIAL_PRINTLN(_ipStr);
  CB_SERIAL_PRINT("[NET] TCP server on port ");
  CB_SERIAL_PRINTLN(kPort);

  return true;
}

bool WiFiNetworkManager::startClient(const char* ssid) {
  stop();

  strncpy(_ssid, ssid, sizeof(_ssid) - 1);
  _ssid[sizeof(_ssid) - 1] = '\0';

  WiFi.mode(WIFI_STA);
  WiFi.begin(_ssid, kAutoPassword);

  _role = NetRole::Client;
  _state = NetState::ClientConnecting;
  _clientConnectStart = millis();
  _wifiJustConnected = false;
  _wifiConnectedMs = 0;
  _hostBuf.reset();
  _hostLastSeen = 0;

  CB_SERIAL_PRINT("[NET] Connecting to ");
  CB_SERIAL_PRINTLN(_ssid);

  return true;
}

uint8_t WiFiNetworkManager::scanForHosts(HostInfo* results,
                                         uint8_t maxResults) {
  CB_SERIAL_PRINTLN("[NET] Scanning for Clockn' Cards hosts...");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  int16_t found = WiFi.scanNetworks();
  if (found <= 0) {
    CB_SERIAL_PRINTLN("[NET] No networks found");
    WiFi.scanDelete();
    return 0;
  }

  uint8_t count = 0;
  for (int16_t i = 0; i < found && count < maxResults; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.startsWith("ClocknCards-")) {
      strncpy(results[count].ssid, ssid.c_str(), 23);
      results[count].ssid[23] = '\0';
      results[count].rssi = WiFi.RSSI(i);
      CB_SERIAL_PRINT("[NET]   Found: ");
      CB_SERIAL_PRINT(results[count].ssid);
      CB_SERIAL_PRINT(" (");
      CB_SERIAL_PRINT(results[count].rssi);
      CB_SERIAL_PRINTLN(" dBm)");
      count++;
    }
  }

  WiFi.scanDelete();
  CB_SERIAL_PRINT("[NET] ");
  CB_SERIAL_PRINT(count);
  CB_SERIAL_PRINTLN(" Clockn' Cards host(s) found");
  return count;
}

void WiFiNetworkManager::stop() {
  if (_role == NetRole::Host) {
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (_clientActive[i]) {
        _clients[i].stop();
        _clientActive[i] = false;
      }
    }
    _server.end();
    WiFi.softAPdisconnect(true);
    CB_SERIAL_PRINTLN("[NET] Host stopped");
  } else if (_role == NetRole::Client) {
    _hostConn.stop();
    WiFi.disconnect(true);
    CB_SERIAL_PRINTLN("[NET] Client disconnected");
  }

  _role = NetRole::None;
  _state = NetState::Idle;
  _ssid[0] = '\0';
  _ipStr[0] = '\0';
}

const char* WiFiNetworkManager::hostIP() const {
  return _ipStr;
}

uint8_t WiFiNetworkManager::clientCount() const {
  uint8_t count = 0;
  for (uint8_t i = 0; i < kMaxClients; i++) {
    if (_clientActive[i]) {
      count++;
    }
  }
  return count;
}

bool WiFiNetworkManager::isClientConnected(uint8_t index) const {
  if (index >= kMaxClients) return false;
  return _clientActive[index];
}

void WiFiNetworkManager::poll() {
  if (_role == NetRole::Host) {
    pollHost();
  } else if (_role == NetRole::Client) {
    pollClient();
  }
}

void WiFiNetworkManager::pollHost() {
  const unsigned long now = millis();

  WiFiClient newClient = _server.accept();
  if (newClient) {
    uint8_t slot = kMaxClients;
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (!_clientActive[i]) {
        slot = i;
        break;
      }
    }

    if (slot < kMaxClients) {
      _clients[slot] = newClient;
      _clients[slot].setNoDelay(true);
      _clientActive[slot] = true;
      _clientBufs[slot].reset();
      _clientLastSeen[slot] = now;

      CB_SERIAL_PRINT("[NET] Client ");
      CB_SERIAL_PRINT(slot);
      CB_SERIAL_PRINT(" connected from ");
      CB_SERIAL_PRINTLN(newClient.remoteIP().toString());

      if (_connectHandler) {
        _connectHandler(slot, _connectCtx);
      }
    } else {
      CB_SERIAL_PRINTLN("[NET] Max clients reached, rejecting");
      newClient.stop();
    }
  }

  for (uint8_t i = 0; i < kMaxClients; i++) {
    if (!_clientActive[i]) continue;

    if (!_clients[i].connected()) {
      CB_SERIAL_PRINT("[NET] Client ");
      CB_SERIAL_PRINT(i);
      CB_SERIAL_PRINTLN(" disconnected (TCP)");
      _clients[i].stop();
      _clientActive[i] = false;
      if (_disconnectHandler) {
        _disconnectHandler(i, _disconnectCtx);
      }
      continue;
    }

    processConnection(_clients[i], _clientBufs[i], i);

    if (millis() - _clientLastSeen[i] > kHeartbeatTimeoutMs) {
      CB_SERIAL_PRINT("[NET] Client ");
      CB_SERIAL_PRINT(i);
      CB_SERIAL_PRINTLN(" timed out (heartbeat)");
      _clients[i].stop();
      _clientActive[i] = false;
      if (_disconnectHandler) {
        _disconnectHandler(i, _disconnectCtx);
      }
    }
  }

  if (now - _lastPingSent >= kHeartbeatIntervalMs) {
    _lastPingSent = now;
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (_clientActive[i]) {
        sendFrame(_clients[i], kPingMsg, kPingLen);
      }
    }
    if (_serialLog) {
      const uint8_t cc = clientCount();
      if (cc > 0) {
        CB_SERIAL_PRINT("[NET] ping -> ");
        CB_SERIAL_PRINT(cc);
        CB_SERIAL_PRINTLN(" client(s)");
      }
    }
  }
}

void WiFiNetworkManager::pollClient() {
  const unsigned long now = millis();

  if (_state == NetState::ClientConnecting) {
    const wl_status_t wifiStatus = WiFi.status();

    if (wifiStatus == WL_CONNECT_FAILED ||
        wifiStatus == WL_NO_SSID_AVAIL) {
      CB_SERIAL_PRINT("[NET] WiFi failed (status ");
      CB_SERIAL_PRINT((int)wifiStatus);
      CB_SERIAL_PRINTLN(wifiStatus == WL_NO_SSID_AVAIL
                         ? " - SSID not found)"
                         : " - auth/connect error)");
      WiFi.disconnect(true);
      _state = NetState::Disconnected;
      return;
    }

    if (wifiStatus == WL_CONNECTED && !_wifiJustConnected) {
      _wifiJustConnected = true;
      _wifiConnectedMs = now;
      CB_SERIAL_PRINT("[NET] WiFi associated, IP: ");
      CB_SERIAL_PRINTLN(WiFi.localIP().toString());
      CB_SERIAL_PRINTLN("[NET] Stabilizing connection...");
      return;
    }

    if (_wifiJustConnected) {
      if (wifiStatus != WL_CONNECTED) {
        CB_SERIAL_PRINTLN("[NET] WiFi dropped during stabilization");
        _wifiJustConnected = false;
        WiFi.disconnect(true);
        _state = NetState::Disconnected;
        return;
      }

      if (now - _wifiConnectedMs < kWifiStabilizeMs) {
        return;
      }

      IPAddress gateway = WiFi.gatewayIP();
      snprintf(_ipStr, sizeof(_ipStr), "%d.%d.%d.%d", gateway[0], gateway[1],
               gateway[2], gateway[3]);

      CB_SERIAL_PRINT("[NET] Connecting TCP to ");
      CB_SERIAL_PRINT(_ipStr);
      CB_SERIAL_PRINT(":");
      CB_SERIAL_PRINTLN(kPort);

      if (_hostConn.connect(gateway, kPort)) {
        _hostConn.setNoDelay(true);
        _state = NetState::Connected;
        _hostLastSeen = now;
        _lastPingSent = now;
        CB_SERIAL_PRINTLN("[NET] TCP connected to host!");
        if (_connectHandler) {
          _connectHandler(0, _connectCtx);
        }
      } else {
        CB_SERIAL_PRINTLN("[NET] TCP connect failed");
        _state = NetState::Disconnected;
      }
      return;
    }

    if (now - _clientConnectStart > kClientConnectTimeoutMs) {
      CB_SERIAL_PRINTLN("[NET] WiFi connect timed out");
      WiFi.disconnect(true);
      _state = NetState::Disconnected;
    }
    return;
  }

  if (_state == NetState::Connected) {
    if (!_hostConn.connected()) {
      CB_SERIAL_PRINTLN("[NET] Lost connection to host (TCP)");
      _hostConn.stop();
      _state = NetState::Disconnected;
      if (_disconnectHandler) {
        _disconnectHandler(0, _disconnectCtx);
      }
      return;
    }

    processConnection(_hostConn, _hostBuf, 0);

    if (millis() - _hostLastSeen > kHeartbeatTimeoutMs) {
      CB_SERIAL_PRINTLN("[NET] Host timed out (heartbeat)");
      _hostConn.stop();
      _state = NetState::Disconnected;
      if (_disconnectHandler) {
        _disconnectHandler(0, _disconnectCtx);
      }
    }
  }
}

void WiFiNetworkManager::processConnection(WiFiClient& client, RxBuffer& buf,
                                           uint8_t index) {
  while (client.available() > 0) {
    const uint8_t b = (uint8_t)client.read();

    switch (buf.phase) {
      case RxBuffer::WaitLen1:
        buf.payloadLen = (uint16_t)b << 8;
        buf.phase = RxBuffer::WaitLen2;
        break;

      case RxBuffer::WaitLen2:
        buf.payloadLen |= b;
        if (buf.payloadLen == 0 || buf.payloadLen > kMaxMessageLen) {
          buf.reset();
          break;
        }
        buf.pos = 0;
        buf.phase = RxBuffer::WaitPayload;
        break;

      case RxBuffer::WaitPayload:
        buf.data[buf.pos++] = b;
        if (buf.pos >= buf.payloadLen) {
          buf.data[buf.pos] = '\0';
          dispatchMessage(index, (const char*)buf.data, buf.payloadLen);
          buf.reset();
        }
        break;
    }
  }
}

void WiFiNetworkManager::dispatchMessage(uint8_t fromIndex, const char* json,
                                         uint16_t len) {
  const unsigned long now = millis();

  if (_role == NetRole::Host) {
    _clientLastSeen[fromIndex] = now;
  } else {
    _hostLastSeen = now;
  }

  if (isPong(json, len)) {
    if (_serialLog) {
      CB_SERIAL_PRINT("[NET] pong <- ");
      if (_role == NetRole::Host) {
        CB_SERIAL_PRINT("client ");
        CB_SERIAL_PRINTLN(fromIndex);
      } else {
        CB_SERIAL_PRINTLN("host");
      }
    }
    return;
  }

  if (isPing(json, len)) {
    if (_serialLog) {
      CB_SERIAL_PRINT("[NET] ping <- ");
      if (_role == NetRole::Host) {
        CB_SERIAL_PRINT("client ");
        CB_SERIAL_PRINTLN(fromIndex);
      } else {
        CB_SERIAL_PRINTLN("host");
      }
    }
    if (_role == NetRole::Client) {
      sendFrame(_hostConn, kPongMsg, kPongLen);
      if (_serialLog) {
        CB_SERIAL_PRINTLN("[NET] pong -> host");
      }
    } else {
      sendFrame(_clients[fromIndex], kPongMsg, kPongLen);
      if (_serialLog) {
        CB_SERIAL_PRINT("[NET] pong -> client ");
        CB_SERIAL_PRINTLN(fromIndex);
      }
    }
    return;
  }

  if (_serialLog) {
    CB_SERIAL_PRINT("[NET] msg <- ");
    if (_role == NetRole::Host) {
      CB_SERIAL_PRINT("client ");
      CB_SERIAL_PRINT(fromIndex);
    } else {
      CB_SERIAL_PRINT("host");
    }
    CB_SERIAL_PRINT(": ");
    CB_SERIAL_PRINTLN(json);
  }

  if (_msgHandler) {
    _msgHandler(fromIndex, json, len, _msgCtx);
  }
}

bool WiFiNetworkManager::sendFrame(WiFiClient& client, const char* json,
                                   uint16_t len) {
  if (!client.connected()) return false;
  const uint8_t header[2] = {(uint8_t)(len >> 8), (uint8_t)(len & 0xFF)};
  client.write(header, 2);
  client.write((const uint8_t*)json, len);
  return true;
}

bool WiFiNetworkManager::sendToClient(uint8_t index, const char* json,
                                      uint16_t len) {
  if (_role != NetRole::Host || index >= kMaxClients || !_clientActive[index]) {
    return false;
  }
  return sendFrame(_clients[index], json, len);
}

bool WiFiNetworkManager::sendToHost(const char* json, uint16_t len) {
  if (_role != NetRole::Client || _state != NetState::Connected) {
    return false;
  }
  return sendFrame(_hostConn, json, len);
}

bool WiFiNetworkManager::broadcast(const char* json, uint16_t len) {
  if (_role != NetRole::Host) return false;
  bool any = false;
  for (uint8_t i = 0; i < kMaxClients; i++) {
    if (_clientActive[i]) {
      sendFrame(_clients[i], json, len);
      any = true;
    }
  }
  return any;
}

void WiFiNetworkManager::setMessageHandler(MessageHandler handler, void* ctx) {
  _msgHandler = handler;
  _msgCtx = ctx;
}

void WiFiNetworkManager::setConnectHandler(PeerHandler handler, void* ctx) {
  _connectHandler = handler;
  _connectCtx = ctx;
}

void WiFiNetworkManager::setDisconnectHandler(PeerHandler handler, void* ctx) {
  _disconnectHandler = handler;
  _disconnectCtx = ctx;
}
