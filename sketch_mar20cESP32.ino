#include <WiFi.h>
#include <WebSocketsServer.h>

#define RXD2 16  // ESP32 RX (Connect to Mega TX1)
#define TXD2 17  // ESP32 TX (Connect to Mega RX1)

const char* ssid = "ZEI";
const char* password = "lol152001";

WebSocketsServer webSocket(81);

String lastCropCommand = ""; // Variable to store the last selected crop

void setup() {
    Serial.begin(115200);
    Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);

    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nWiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    webSocket.begin();
    webSocket.onEvent(webSocketEvent);
}

void loop() {
    webSocket.loop();

    // Read data from Arduino Mega and send to WebSocket
    if (Serial2.available()) {
        String data = Serial2.readStringUntil('\n');
        Serial.println("Received from Mega: " + data);
        webSocket.broadcastTXT(data);  // Send data to Flutter app
    }
}

// Handle WebSocket events
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
    if (type == WStype_TEXT) {
        String command = String((char *)payload);
        command.trim();
        Serial.println("Command received from Flutter: " + command);

        // Save custom crop command only
        if (command.startsWith("SET_CROP_CUSTOM|")) {
            lastCropCommand = command;
            Serial.println("Saved custom crop: " + lastCropCommand);
        }

        // If AUTOMATION_ON, re-send last crop (even if custom)
        if (command == "AUTOMATION_ON" && lastCropCommand != "") {
            Serial.println("Re-sending last crop: " + lastCropCommand);
            Serial2.println(lastCropCommand);
        }

        // Always forward original command to Mega
        Serial2.println(command);
    }
}
