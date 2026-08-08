#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h> // Nodig voor WiFiManager
#include <DNSServer.h> // Nodig voor WiFiManager
#include <WiFiManager.h> // Voeg hem HIER toe

#include "my_wifi.h"


// Start de webserver op poort 80 (standaard HTTP poort)
AsyncWebServer server(80);
AsyncWebSocket ws("/ws"); // WebSocket verbinding op /ws

// De uitgebreide HTML met de omdraaide kleuren voor de TEST-knop
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32 Wuffum RF Controller</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial, sans-serif; text-align: center; margin: 0; padding: 20px; background: #f4f4f4; }
        .card { background: white; padding: 20px; margin: 20px auto; max-width: 400px; border-radius: 10px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); }
        h1 { color: #333; }
        label { font-weight: bold; display: block; margin-top: 15px; }
        input[type="range"] { width: 100%; margin: 10px 0; }
        input[type="number"] { width: 60%; padding: 8px; font-size: 16px; text-align: center; }
        button { padding: 8px 15px; font-size: 16px; margin: 5px; cursor: pointer; }
        .value-display { font-size: 14px; color: #666; }
        
        /* Stijl voor de Test Knop (Kleuren Omgedraaid) */
        .btn-test { font-weight: bold; width: 80%; padding: 12px; border-radius: 5px; border: none; color: white; transition: 0.3s; }
        .btn-off { background: #2ecc71; } /* NU GROEN als het UIT staat */
        .btn-on { background: #e74c3c; }  /* NU ROOD als het AAN staat */
    </style>
</head>
<body>
    <h1>Digi Wuffum RF Controller</h1>
    
    <div class="card">
        <label>Frequentie (MHz) 50KHz stepsize:</label>
        <input type="number" id="freqInput" step="0.05" value="1279.35">
        <button onclick="sendFreq()">Set</button>
    </div>

    <div class="card">
        <label>Crystal correctieOffset ( e.g. -0.0001 )</label>
        <input type="number" id="CrystalOffset" value="-0.0011">
        <button onclick="sendOffset()">Set</button>
    </div>    

    <div class="card">
        <h3>Systeem Status</h3>
        <button id="testBtn" class="btn-test btn-off" onclick="toggleTest()">TEST MODE IS: UIT</button>
    </div>

   <div class="card">
        <h3>FPGA Tuning</h3>
        
        <label>I Channel (-511 tot 511): <span id="val0" class="value-display">0</span></label>
        <div class="slider-container">  
            <input type="range" id="slide0" min="-511" max="511" value="0" oninput="sendSlider(0, this.value)">
            <button type="button" onclick="stepSlider(0, -1)" style="padding: 2px 8px; font-size: 12px;">-</button>
            <button type="button" onclick="stepSlider(0, 1)" style="padding: 2px 8px; font-size: 12px;">+</button>
        </div>

        <label>Q Channel (-511 tot 511): <span id="val1" class="value-display">0</span></label>
        <div class="slider-container">
            <input type="range" id="slide1" min="-511" max="511" value="0" oninput="sendSlider(1, this.value)">
            <button type="button" onclick="stepSlider(1, -1)" style="padding: 2px 8px; font-size: 12px;">-</button>
            <button type="button" onclick="stepSlider(1, 1)" style="padding: 2px 8px; font-size: 12px;">+</button>
        </div>

        <label>P Phase (0 tot 1000): <span id="val2" class="value-display">100</span></label>
        <div class="slider-container">
            <input type="range" id="slide2" min="0" max="1000" value="100" oninput="sendSlider(2, this.value)">
            <button type="button" onclick="stepSlider(2, -1)" style="padding: 2px 8px; font-size: 12px;">-</button>
            <button type="button" onclick="stepSlider(2, 1)" style="padding: 2px 8px; font-size: 12px;">+</button>
        </div>

        <label>B Balance (-511 tot 511): <span id="val4" class="value-display">0</span></label>
        <div class="slider-container">
            <input type="range" id="slide4" min="-511" max="511" value="0" oninput="sendSlider(4, this.value)">
            <button type="button" onclick="stepSlider(4, -1)" style="padding: 2px 8px; font-size: 12px;">-</button>
            <button type="button" onclick="stepSlider(4, 1)" style="padding: 2px 8px; font-size: 12px;">+</button>       
        </div>

        <label>D ADF Power (0 tot 3): <span id="val5" class="value-display">0</span></label>
        <div class="slider-container">
            <input type="range" id="slide5" min="0" max="3" value="0" oninput="sendSlider(5, this.value)">
            <button type="button" onclick="stepSlider(5, -1)" style="padding: 2px 8px; font-size: 12px;">-</button>
            <button type="button" onclick="stepSlider(5, 1)" style="padding: 2px 8px; font-size: 12px;">+</button>
        </div>
    </div>

    <script>
        var gateway = `ws://${window.location.hostname}/ws`;
        var websocket;
        var testState = 0; // Onthoudt of test aan (1) of uit (0) is
        
        function initWebSocket() {
            websocket = new WebSocket(gateway);
            websocket.onmessage = onMessage;
            
            websocket.onclose = function(e) {
                setTimeout(initWebSocket, 2000);
            };
        }

        function onMessage(event) {
            var data = JSON.parse(event.data);
            if(data.freq) document.getElementById('freqInput').value = data.freq;
            if(data.offset !== undefined) document.getElementById('CrystalOffset').value = data.offset;

            if(data.v) {
                for(var i=0; i<=5; i++) {
                    if(document.getElementById('slide'+i)) {
                        document.getElementById('slide'+i).value = data.v[i];
                        document.getElementById('val'+i).innerText = data.v[i];
                    }
                }
                updateTestButtonVisuals(data.v[3]);
            }
        }

        function updateTestButtonVisuals(state) {
            testState = parseInt(state); 
            var btn = document.getElementById('testBtn');
            if (btn) {
                if(testState == 1) {
                    btn.innerText = "TEST MODE IS: AAN";
                    btn.className = "btn-test btn-on";  /* Wordt rood via CSS (.btn-on) */
                } else {
                    btn.innerText = "TEST MODE IS: UIT";
                    btn.className = "btn-test btn-off"; /* Wordt groen via CSS (.btn-off) */
                }
            }
        }

        function toggleTest() {
            var nextState = (testState == 0) ? 1 : 0;
            updateTestButtonVisuals(nextState);
            
            if (websocket.readyState === WebSocket.OPEN) {
                websocket.send(`CH:3:${nextState}`);
            }
        }

        function sendSlider(ch, val) {
            document.getElementById('val'+ch).innerText = val;
            if (websocket.readyState === WebSocket.OPEN) {
                websocket.send(`CH:${ch}:${val}`);
            }
        }

        function stepSlider(ch, direction)
        {
            var slider = document.getElementById("slide" + ch);
            if (slider)
            {
                var newValue = parseInt(slider.value) + direction;
                if (newValue >= parseInt(slider.min) && newValue <= parseInt(slider.max))
                {
                    slider.value = newValue;
                    sendSlider(ch, newValue);
                }
            }
        }        

        function sendFreq() {
            var f = document.getElementById('freqInput').value;
            if (websocket.readyState === WebSocket.OPEN) {
                websocket.send(`FR:${f}`);
            }
        }

        function sendOffset() {
            var c = document.getElementById('CrystalOffset').value;
            if (websocket.readyState === WebSocket.OPEN) {
                websocket.send(`CO:${c}`);
            }
        }        

        window.onload = initWebSocket;
    </script>
</body>
</html>
)rawliteral";

// void sendStateToAll() {
//   String status = "{\"freq\":" + String(currentFreq, 2) + ",\"v\":[" + 
//                   String(values[0]) + "," + String(values[1]) + "," + 
//                   String(values[2]) + "," + String(values[3]) + "," + String(values[4]) + "," + String(pwr) + "]}";
//   ws.textAll(status);
// }

void sendStateToAll() 
{
    String status = "{\"freq\":" + String(currentFreq, 2) + 
                    ",\"offset\":" + String(correctieOffset, 6) + 
                    ",\"v\":[" + String(values[0]) + "," + String(values[1]) + "," + 
                    String(values[2]) + "," + String(values[3]) + "," + String(values[4]) + "," + String(pwr) + "]}";
    ws.textAll(status);
}

void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
  AwsFrameInfo *info = (AwsFrameInfo*)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
    data[len] = 0;
    String message = (char*)data;
    
    if (message.startsWith("CH:")) {
      int firstColon = message.indexOf(':');
      int secondColon = message.indexOf(':', firstColon + 1);
      int ch = message.substring(firstColon + 1, secondColon).toInt();
      int val = message.substring(secondColon + 1).toInt();
      
      if (ch == 5)
      {
        pwr = val;
        updateFrequency(currentFreq, pwr, correctieOffset);
      }
      else
      {
        values[ch] = val; 
        StartTime = millis(); 
        toFPGA(ch, values);  
      }
      sendStateToAll();
    }
    
    if (message.startsWith("FR:")) {
      float f = message.substring(3).toFloat();
      //updateFrequency(f, 0, correctieOffset);
      updateFrequency(f, pwr, correctieOffset); 
      sendStateToAll();
    }  

    // --- HANDLES CRYSTAL OFFSET SET ---
    if (message.startsWith("CO:")) 
    {
        correctieOffset = message.substring(3).toFloat(); // Sla de nieuwe offset op
        StartTime = millis(); // Start de 10-seconden timer zodat de offset ook in de EEPROM wordt opgeslagen!
        
        Serial.print("[Web] Gecorrigeerde frequentie-offset ingesteld via Web: ");
        Serial.println(correctieOffset, 6);
        
        updateFrequency(currentFreq, pwr, correctieOffset); // Bereken de registers opnieuw met de nieuwe offset
        sendStateToAll();
    }
  }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
             void *arg, uint8_t *data, size_t len) {
  switch (type) {
    case WS_EVT_CONNECT: {
      // String status = "{\"freq\":" + String(currentFreq, 2) + ",\"v\":[" + 
      //                 String(values[0]) + "," + String(values[1]) + "," + 
      //                 String(values[2]) + "," + String(values[3]) + "," + String(values[4]) + "]}";
      // client->text(status);
      String status = "{\"freq\":" + String(currentFreq, 2) + 
                      ",\"offset\":" + String(correctieOffset, 6) + 
                      ",\"v\":[" + String(values[0]) + "," + String(values[1]) + "," + 
                      String(values[2]) + "," + String(values[3]) + "," + String(values[4]) + "," + String(pwr) + "]}";
      client->text(status);
      break;
    }
    case WS_EVT_DATA:
      handleWebSocketMessage(arg, data, len);
      break;
    default:
      break;
  }
}

// Definieer de pin voor je fysieke resetknop
#define WIFI_RESET_PIN 4 

// Deze functie wordt direct uitgevoerd zodra je op "Save" klikt in het portaal
void saveWifiCallback() {
  Serial.println("\n[Wi-Fi] Nieuwe gegevens ontvangen en opgeslagen!");
  Serial.println("[Wi-Fi] ESP32 herstart nu over 2 seconden om schoon te verbinden...");
  delay(2000);
  ESP.restart(); 
}

void initWiFiAndWebserver() {
  WiFiManager wm;

  // Koppel de herstart-functie aan de Save-knop van het portaal
  wm.setSaveConfigCallback(saveWifiCallback);

  // 1. FYSIEKE RESETKNOP CONTROLEREN
  pinMode(WIFI_RESET_PIN, INPUT_PULLUP);

  Serial.println("\n[Wi-Fi] Controleer fysieke resetknop...");
  
  if (digitalRead(WIFI_RESET_PIN) == LOW) {
    Serial.println("[Wi-Fi] Knop ingedrukt! Houd de knop 3 seconden vast om Wi-Fi te resetten...");
    delay(3000);
    
    if (digitalRead(WIFI_RESET_PIN) == LOW) {
      Serial.println("[Wi-Fi] Geverifieerd! Oude Wi-Fi-instellingen worden nu gewist...");
      
      wm.resetSettings();          
      WiFi.disconnect(true, true); 
      
      Serial.println("[Wi-Fi] Geheugen volledig gewist. ESP32 start nu opnieuw op in Portaal-modus!");
      delay(1000);
      ESP.restart(); 
    } else {
      Serial.println("[Wi-Fi] Knop te vroeg losgelaten. Normale opstartprocedure.");
    }
  }

  // 2. BASIS STABIELE VERBINDINGSTART
  // Alle ingewikkelde time-outs en geforceerde portal-aan/uit switches zijn hier nu uitgewist.
  Serial.println("[Wi-Fi] Start autoConnect...");
  
  // Dit start de standaard WiFiManager cyclus. 
  // Als er wifi bekend is verbindt hij, zo niet, dan start hij de AP "ESP32_Configuratie"
  wm.autoConnect("ESP32_Wufum_Wifi_Select", "");

  // Als de code hier verdergaat, is de verbinding gelukt!
  Serial.println("");
  Serial.println("[Wi-Fi] Succesvol verbonden met het Wi-Fi netwerk!");
  Serial.print("[Wi-Fi] Surf naar: http://");
  Serial.println(WiFi.localIP());

  // 3. JOUW EIGEN ASYNC WEBSERVER EN WEBSOCKETS STARTEN
  ws.onEvent(onEvent);
  server.addHandler(&ws);

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", index_html);
  });

  server.begin();
  Serial.println("[Webserver] AsyncWebServer is succesvol gestart!");
}

