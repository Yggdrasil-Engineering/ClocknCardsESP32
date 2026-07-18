#pragma once

#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiServer.h>
#include <stdint.h>

enum class NetRole : uint8_t { None, Host, Client };

enum class NetState : uint8_t {
  Idle,
  HostListening,
  ClientConnecting,
  Connected,
  Disconnected
};

class WiFiNetworkManager {
 public:
  static constexpr uint8_t kMaxClients = 5;
  static constexpr uint16_t kPort = 7331;
  static constexpr uint16_t kMaxMessageLen = 512;
  static constexpr uint32_t kHeartbeatIntervalMs = 2000;
  static constexpr uint32_t kHeartbeatTimeoutMs = 6000;
  static constexpr uint32_t kClientConnectTimeoutMs = 10000;
  static constexpr uint8_t kMaxScanResults = 8;

  struct HostInfo {
    char ssid[24];
    int32_t rssi;
  };

  using MessageHandler = void (*)(uint8_t fromIndex, const char* json,
                                  uint16_t len, void* ctx);
  using PeerHandler = void (*)(uint8_t index, void* ctx);

  bool startHost();
  bool startClient(const char* ssid);
  void stop();

  uint8_t scanForHosts(HostInfo* results, uint8_t maxResults);

  void poll();

  NetRole role() const { return _role; }
  NetState state() const { return _state; }
  const char* ssid() const { return _ssid; }
  const char* hostIP() const;

  uint8_t clientCount() const;
  bool isClientConnected(uint8_t index) const;

  bool sendToClient(uint8_t index, const char* json, uint16_t len);
  bool sendToHost(const char* json, uint16_t len);
  bool broadcast(const char* json, uint16_t len);

  void setMessageHandler(MessageHandler handler, void* ctx = nullptr);
  void setConnectHandler(PeerHandler handler, void* ctx = nullptr);
  void setDisconnectHandler(PeerHandler handler, void* ctx = nullptr);

  void setSerialLog(bool on) { _serialLog = on; }

 private:
  struct RxBuffer {
    enum Phase : uint8_t { WaitLen1, WaitLen2, WaitPayload };
    uint8_t data[kMaxMessageLen + 1];
    uint16_t pos = 0;
    uint16_t payloadLen = 0;
    Phase phase = WaitLen1;
    void reset() {
      pos = 0;
      payloadLen = 0;
      phase = WaitLen1;
    }
  };

  void pollHost();
  void pollClient();
  void processConnection(WiFiClient& client, RxBuffer& buf, uint8_t index);
  bool sendFrame(WiFiClient& client, const char* json, uint16_t len);
  void dispatchMessage(uint8_t fromIndex, const char* json, uint16_t len);
  void generateSSID();

  NetRole _role = NetRole::None;
  NetState _state = NetState::Idle;
  char _ssid[24] = {};
  char _ipStr[16] = {};
  bool _serialLog = false;

  WiFiServer _server{kPort, kMaxClients};
  WiFiClient _clients[kMaxClients];
  RxBuffer _clientBufs[kMaxClients];
  bool _clientActive[kMaxClients] = {};
  unsigned long _clientLastSeen[kMaxClients] = {};

  WiFiClient _hostConn;
  RxBuffer _hostBuf;
  unsigned long _hostLastSeen = 0;
  unsigned long _clientConnectStart = 0;
  bool _wifiJustConnected = false;
  unsigned long _wifiConnectedMs = 0;
  static constexpr uint32_t kWifiStabilizeMs = 500;

  unsigned long _lastPingSent = 0;

  MessageHandler _msgHandler = nullptr;
  void* _msgCtx = nullptr;
  PeerHandler _connectHandler = nullptr;
  void* _connectCtx = nullptr;
  PeerHandler _disconnectHandler = nullptr;
  void* _disconnectCtx = nullptr;
};
