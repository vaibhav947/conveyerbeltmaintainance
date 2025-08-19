#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <DHT.h>
#include <Adafruit_MLX90614.h>
#include <Adafruit_INA219.h>

#define DHTPIN 14  // D5
#define DHTTYPE DHT11
#define VIBRATION_PIN 13  // D7
#define SPEED_PIN 12      // D6
#define SDA_PIN 4         // D2
#define SCL_PIN 5         // D1

const char* ssid = "Anish";
const char* password = "12345567";

DHT dht(DHTPIN, DHTTYPE);
Adafruit_MLX90614 mlx = Adafruit_MLX90614();
Adafruit_INA219 ina219;

ESP8266WebServer server(80);

// Simplified RPM variables for low-speed motor
volatile unsigned long pulseCount = 0;
float rpm = 0;
unsigned long operatingHours = 0;
unsigned long systemStartTime = 0;

// For 30-50 RPM motor: measure over longer periods for accuracy
#define MEASUREMENT_PERIOD 30000  // 30 seconds for low RPM accuracy
unsigned long lastRPMCalculation = 0;
unsigned long pulsesAtLastCalculation = 0;

// MLX90614 diagnostic variables
bool mlxSensorWorking = false;
float lastValidTemp = 25.0;  // Fallback temperature
int mlxErrorCount = 0;

// Embedded HTML - Enhanced with status display like original
const char* htmlPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>Conveyor Belt Monitor</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial, sans-serif; margin: 20px; }
        .container { max-width: 1200px; margin: 0 auto; }
        .status-card { 
            background: #f0f0f0; 
            padding: 20px; 
            margin: 10px 0; 
            border-radius: 10px; 
            border-left: 5px solid #4CAF50;
        }
        .warning { border-left-color: #ff9800; }
        .critical { border-left-color: #f44336; }
        .error { border-left-color: #f44336; background: #ffebee; }
        .sensor-grid { 
            display: grid; 
            grid-template-columns: repeat(auto-fit, minmax(250px, 1fr)); 
            gap: 20px; 
        }
        .sensor-value { font-size: 24px; font-weight: bold; }
        .sensor-status { font-size: 14px; color: #666; margin-top: 5px; }
        .timestamp { color: #666; font-size: 12px; }
        .debug-info { background: #e8f5e8; padding: 15px; margin: 10px 0; border-radius: 5px; }
        button { 
            background: #4CAF50; 
            color: white; 
            padding: 10px 20px; 
            border: none; 
            border-radius: 5px; 
            cursor: pointer; 
            margin: 5px;
        }
        button:hover { background: #45a049; }
        .power-section { 
            background: #e3f2fd; 
            border-left-color: #2196F3; 
        }
        .rpm-section { 
            background: #f3e5f5; 
            border-left-color: #9c27b0; 
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>Conveyor Belt Predictive Maintenance</h1>
        
        <div id="debugInfo" class="debug-info">
            <strong>System Status:</strong>
            <div id="debugText">Starting up...</div>
        </div>
        
        <div id="systemStatus" class="status-card">
            <h3>System Status: <span id="statusText">Loading...</span></h3>
            <div class="timestamp">Last Updated: <span id="lastUpdate">--</span></div>
        </div>
        
        <div class="sensor-grid">
            <div class="status-card rpm-section">
                <h3>Motor RPM</h3>
                <div class="sensor-value" id="rpm">--</div>
                <div class="sensor-status">
                    Pulses: <span id="pulseCount">--</span><br>
                </div>
            </div>
            
            <div class="status-card" id="tempCard">
                <h3>Motor Temperature</h3>
                <div class="sensor-value" id="motorTemp">--°C</div>
                <div class="sensor-status" id="tempStatus">Checking sensor...</div>
            </div>
            
            <div class="status-card">
                <h3>Ambient Temperature</h3>
                <div class="sensor-value" id="ambientTemp">--°C</div>
                <div class="sensor-status" id="ambientStatus">DHT11 Sensor</div>
            </div>
            
            <div class="status-card">
                <h3>Humidity</h3>
                <div class="sensor-value" id="humidity">--%</div>
                <div class="sensor-status" id="humidityStatus">DHT11 Sensor</div>
            </div>
            
            <div class="status-card power-section">
                <h3>Voltage</h3>
                <div class="sensor-value" id="voltage">--V</div>
                <div class="sensor-status" id="voltageStatus">INA219 Sensor</div>
            </div>
            
            <div class="status-card power-section">
                <h3>Current</h3>
                <div class="sensor-value" id="current">--A</div>
                <div class="sensor-status" id="currentStatus">INA219 Sensor</div>
            </div>
            
            <div class="status-card power-section">
                <h3>Power</h3>
                <div class="sensor-value" id="power">--W</div>
                <div class="sensor-status" id="powerStatus">INA219 Sensor</div>
            </div>
            
            <div class="status-card">
                <h3>Vibration</h3>
                <div class="sensor-value" id="vibration">--</div>
                <div class="sensor-status">Digital Sensor</div>
            </div>
            
            <div class="status-card">
                <h3>Operating Hours</h3>
                <div class="sensor-value" id="operatingHours">--</div>
                <div class="sensor-status">System Uptime</div>
            </div>
        </div>
        
        <div style="text-align: center; margin-top: 30px;">
            <button onclick="refreshData()">Refresh Data</button>
            <button onclick="resetRPM()">Reset RPM Counter</button>
            <button onclick="testTempSensor()">Test Temperature Sensor</button>
            <button onclick="downloadData()">Download Data</button>
        </div>
    </div>

    <script>
        function updateDebug(message) {
            document.getElementById('debugText').innerHTML = 
                new Date().toLocaleTimeString() + ': ' + message;
        }
        
        function refreshData() {
            updateDebug('Fetching sensor data...');
            fetch('/api/data')
                .then(response => response.json())
                .then(data => {
                    // RPM Display
                    document.getElementById('rpm').textContent = data.rpm.toFixed(1);
                    document.getElementById('pulseCount').textContent = data.totalPulses;
                    
                    // Temperature with error handling
                    const tempCard = document.getElementById('tempCard');
                    const tempStatus = document.getElementById('tempStatus');
                    
                    if (data.tempSensorWorking) {
                        document.getElementById('motorTemp').textContent = data.motorTemp.toFixed(1) + '°C';
                        tempStatus.textContent = 'MLX90614 - Working';
                        tempCard.className = 'status-card';
                    } else {
                        document.getElementById('motorTemp').textContent = 'ERROR';
                        tempStatus.textContent = 'MLX90614 - ' + data.tempError;
                        tempCard.className = 'status-card error';
                    }
                    
                    // Other sensors
                    document.getElementById('ambientTemp').textContent = data.ambientTemp.toFixed(1) + '°C';
                    document.getElementById('humidity').textContent = data.humidity.toFixed(1) + '%';
                    document.getElementById('voltage').textContent = data.voltage.toFixed(2) + 'V';
                    document.getElementById('current').textContent = data.current.toFixed(2) + 'A';
                    document.getElementById('power').textContent = data.power.toFixed(2) + 'W';
                    document.getElementById('vibration').textContent = data.vibrationDetected ? 'DETECTED' : 'NORMAL';
                    document.getElementById('operatingHours').textContent = data.operatingHours + 'h';
                    
                    // Update system status based on alert level
                    const statusElement = document.getElementById('systemStatus');
                    const statusText = document.getElementById('statusText');
                    
                    if (data.alertLevel === 0) {
                        statusElement.className = 'status-card';
                        statusText.textContent = 'NORMAL';
                    } else if (data.alertLevel === 1) {
                        statusElement.className = 'status-card warning';
                        statusText.textContent = 'WARNING';
                    } else {
                        statusElement.className = 'status-card critical';
                        statusText.textContent = 'CRITICAL';
                    }
                    
                    // Update sensor statuses
                    document.getElementById('ambientStatus').textContent = data.ambientTemp > 0 ? 'DHT11 - Working' : 'DHT11 - Error';
                    document.getElementById('humidityStatus').textContent = data.humidity > 0 ? 'DHT11 - Working' : 'DHT11 - Error';
                    document.getElementById('voltageStatus').textContent = data.voltage > 0 ? 'INA219 - Working' : 'INA219 - Error';
                    document.getElementById('currentStatus').textContent = 'INA219 - Working';
                    document.getElementById('powerStatus').textContent = 'INA219 - Working';
                    
                    document.getElementById('lastUpdate').textContent = new Date().toLocaleString();
                    updateDebug('Data updated successfully');
                })
                .catch(error => {
                    updateDebug('Error: ' + error.message);
                });
        }
        
        function resetRPM() {
            updateDebug('Resetting RPM counter...');
            fetch('/api/reset-rpm', {method: 'POST'})
                .then(response => response.json())
                .then(data => {
                    updateDebug('RPM counter reset');
                    refreshData();
                })
                .catch(error => {
                    updateDebug('Reset error: ' + error.message);
                });
        }
        
        function testTempSensor() {
            updateDebug('Testing temperature sensor...');
            fetch('/api/test-temp')
                .then(response => response.json())
                .then(data => {
                    updateDebug('Temp sensor test: ' + data.status + ' - ' + data.message);
                })
                .catch(error => {
                    updateDebug('Test error: ' + error.message);
                });
        }
        
        function downloadData() {
            window.open('/api/download', '_blank');
        }
        
        // Auto-refresh every 15 seconds (good for low RPM)
        setInterval(refreshData, 15000);
        
        // Initial load
        setTimeout(refreshData, 2000);
    </script>
</body>
</html>
)rawliteral";

// Simple interrupt handler for low RPM
void IRAM_ATTR countPulse() {
  static unsigned long lastPulse = 0;
  unsigned long now = millis();

  // Simple debounce: ignore pulses within 50ms (for 30-50 RPM this is fine)
  if (now - lastPulse > 50) {
    pulseCount++;
    lastPulse = now;
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("Starting Low RPM Conveyor Monitor...");

  dht.begin();
  Serial.println("DHT11 initialized");

  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("I2C initialized on pins SDA:" + String(SDA_PIN) + " SCL:" + String(SCL_PIN));

  // Initialize MLX90614 with diagnostics
  delay(100);  // Give sensor time to initialize
  Serial.println("Attempting to initialize MLX90614...");

  if (mlx.begin()) {
    Serial.println("MLX90614 initialized successfully");
    mlxSensorWorking = true;

    // Test read to verify communication
    float testTemp = mlx.readObjectTempC();
    Serial.print("MLX90614 test reading: ");
    Serial.println(testTemp);

    if (testTemp > 1000 || testTemp < -40) {
      Serial.println("MLX90614 reading out of range - sensor may be faulty");
      mlxSensorWorking = false;
    }
  } else {
    Serial.println("MLX90614 initialization failed!");
    mlxSensorWorking = false;
  }

  // Initialize INA219 with diagnostics
  if (ina219.begin()) {
    Serial.println("INA219 initialized successfully");
    // Test reading
    float testVoltage = ina219.getBusVoltage_V();
    Serial.print("INA219 test voltage: ");
    Serial.println(testVoltage);
  } else {
    Serial.println("INA219 initialization failed!");
  }

  pinMode(VIBRATION_PIN, INPUT);
  pinMode(SPEED_PIN, INPUT_PULLUP);

  // For low RPM, use RISING edge and simple debounce
  attachInterrupt(digitalPinToInterrupt(SPEED_PIN), countPulse, RISING);
  Serial.println("RPM sensor configured for low speed operation");

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected! IP address: ");
  Serial.println(WiFi.localIP());

  systemStartTime = millis();
  lastRPMCalculation = millis();
  pulsesAtLastCalculation = 0;

  // Setup web server
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html", htmlPage);
  });

  server.on("/api/data", HTTP_GET, handleAPI);
  server.on("/api/reset-rpm", HTTP_POST, handleResetRPM);
  server.on("/api/test-temp", HTTP_GET, handleTestTemp);
  server.on("/api/download", HTTP_GET, handleDownload);

  server.enableCORS(true);
  server.begin();
  Serial.println("Web server started");
  Serial.println("===================");
}

void loop() {
  server.handleClient();
  updateSimpleRPM();

  // Debug info every 30 seconds
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug > 30000) {
    printDebugInfo();
    lastDebug = millis();
  }
}

void updateSimpleRPM() {
  unsigned long now = millis();

  // Calculate RPM every 30 seconds for low RPM accuracy
  if (now - lastRPMCalculation >= MEASUREMENT_PERIOD) {
    unsigned long pulsesSinceLastCalculation = pulseCount - pulsesAtLastCalculation;
    unsigned long timePeriod = now - lastRPMCalculation;

    // RPM = (pulses * 60000) / (time_in_ms * pulses_per_revolution)
    // For low RPM motors, divide by 2 to account for sensor sensitivity
    // Assuming 2 pulses per revolution (common for optical encoders)
    rpm = (float(pulsesSinceLastCalculation) * 30000.0) / (float(timePeriod) * 2.0);

    // Additional filtering for very low RPM
    if (rpm < 1.0) {
      rpm = 0.0;  // Filter out noise at very low speeds
    }

    // Update for next calculation
    pulsesAtLastCalculation = pulseCount;
    lastRPMCalculation = now;

    Serial.print("RPM calculated: ");
    Serial.print(rpm);
    Serial.print(" (");
    Serial.print(pulsesSinceLastCalculation);
    Serial.println(" pulses in last 30 seconds)");
  }

  // Update operating hours
  operatingHours = (now - systemStartTime) / 3600000;
}

float readMLXTemperature() {
  if (!mlxSensorWorking) {
    return lastValidTemp;  // Return last known good temperature
  }

  float temp = mlx.readObjectTempC();

  // Check for common MLX90614 error values
  if (temp > 1000 || temp < -40 || isnan(temp)) {
    mlxErrorCount++;
    Serial.print("MLX90614 error reading: ");
    Serial.println(temp);

    if (mlxErrorCount > 3) {
      Serial.println("MLX90614 sensor marked as faulty");
      mlxSensorWorking = false;
    }

    return lastValidTemp;
  } else {
    mlxErrorCount = 0;  // Reset error count on good reading
    lastValidTemp = temp;
    return temp;
  }
}

String getMLXErrorMessage() {
  if (mlxErrorCount > 0) {
    return "Reading errors: " + String(mlxErrorCount);
  }
  return "Communication failed";
}

void printDebugInfo() {
  Serial.println("=== LOW RPM SYSTEM DEBUG ===");
  Serial.print("Total Pulses: ");
  Serial.println(pulseCount);
  Serial.print("Current RPM: ");
  Serial.println(rpm);
  Serial.print("Operating Hours: ");
  Serial.println(operatingHours);

  Serial.print("MLX90614 Status: ");
  if (mlxSensorWorking) {
    float temp = readMLXTemperature();
    Serial.print("Working - ");
    Serial.print(temp);
    Serial.println("°C");
  } else {
    Serial.print("Failed - Error count: ");
    Serial.println(mlxErrorCount);
  }

  Serial.print("DHT11 - Temp: ");
  Serial.print(dht.readTemperature());
  Serial.print("°C, Humidity: ");
  Serial.print(dht.readHumidity());
  Serial.println("%");

  Serial.print("INA219 - Voltage: ");
  Serial.print(ina219.getBusVoltage_V());
  Serial.print("V, Current: ");
  Serial.print(ina219.getCurrent_mA());
  Serial.println("mA");

  Serial.println("=============================");
}

void handleAPI() {
  Serial.println("API request received");

  float ambient = dht.readTemperature();
  float humidity = dht.readHumidity();
  float motorTemp = readMLXTemperature();

  float voltage = ina219.getBusVoltage_V();
  float current = ina219.getCurrent_mA() / 1000.0;
  float power = ina219.getPower_mW() / 1000.0;

  bool vibrationDetected = digitalRead(VIBRATION_PIN);

  // Handle NaN values
  if (isnan(ambient)) ambient = 0.0;
  if (isnan(humidity)) humidity = 0.0;
  if (isnan(voltage)) voltage = 0.0;
  if (isnan(current)) current = 0.0;
  if (isnan(power)) power = 0.0;

  // Enhanced alert logic like the original code
  int alertLevel = 0;

  // Warning conditions (Level 1)
  if (mlxSensorWorking && motorTemp > 50) alertLevel = 1;
  if (current > 1.5) alertLevel = 1;
  if (power > 50) alertLevel = 1;

  // Critical conditions (Level 2)
  if (mlxSensorWorking && motorTemp > 60) alertLevel = 2;
  if (current > 2.0) alertLevel = 2;
  if (power > 100) alertLevel = 2;
  if (vibrationDetected) alertLevel = 2;

  String json = "{";
  json += "\"rpm\":" + String(rpm, 1) + ",";
  json += "\"totalPulses\":" + String(pulseCount) + ",";
  json += "\"motorTemp\":" + String(motorTemp, 1) + ",";
  json += "\"tempSensorWorking\":" + String(mlxSensorWorking ? "true" : "false") + ",";
  json += "\"tempError\":\"" + getMLXErrorMessage() + "\",";
  json += "\"ambientTemp\":" + String(ambient, 1) + ",";
  json += "\"humidity\":" + String(humidity, 1) + ",";
  json += "\"voltage\":" + String(voltage, 2) + ",";
  json += "\"current\":" + String(current, 3) + ",";
  json += "\"power\":" + String(power, 2) + ",";
  json += "\"vibrationDetected\":" + String(vibrationDetected ? "true" : "false") + ",";
  json += "\"operatingHours\":" + String(operatingHours) + ",";
  json += "\"alertLevel\":" + String(alertLevel);
  json += "}";

  server.send(200, "application/json", json);
}

void handleResetRPM() {
  pulseCount = 0;
  rpm = 0;
  pulsesAtLastCalculation = 0;
  lastRPMCalculation = millis();

  Serial.println("RPM counter reset");
  server.send(200, "application/json", "{\"status\":\"success\"}");
}

void handleTestTemp() {
  Serial.println("Temperature sensor test requested");

  String status = "error";
  String message = "Unknown error";

  if (mlxSensorWorking) {
    float temp = mlx.readObjectTempC();
    if (temp > 1000) {
      message = "Sensor reading too high: " + String(temp) + "°C - Check sensor connection";
    } else if (temp < -40) {
      message = "Sensor reading too low: " + String(temp) + "°C - Check sensor connection";
    } else {
      status = "success";
      message = "Sensor working correctly: " + String(temp) + "°C";
    }
  } else {
    message = "Sensor communication failed - Check I2C wiring (SDA/SCL)";
  }

  String json = "{\"status\":\"" + status + "\",\"message\":\"" + message + "\"}";
  server.send(200, "application/json", json);
}

void handleDownload() {
  String csv = "Time,RPM,TotalPulses,MotorTemp,TempSensorWorking,AmbientTemp,Humidity,Voltage,Current,Power,Vibration,OperatingHours\n";
  csv += "Now," + String(rpm, 1) + ",";
  csv += String(pulseCount) + ",";
  csv += String(readMLXTemperature(), 1) + ",";
  csv += String(mlxSensorWorking ? "Yes" : "No") + ",";
  csv += String(dht.readTemperature(), 1) + ",";
  csv += String(dht.readHumidity(), 1) + ",";
  csv += String(ina219.getBusVoltage_V(), 2) + ",";
  csv += String(ina219.getCurrent_mA() / 1000.0, 3) + ",";
  csv += String(ina219.getPower_mW() / 1000.0, 2) + ",";
  csv += String(digitalRead(VIBRATION_PIN) ? "Yes" : "No") + ",";
  csv += String(operatingHours) + "\n";

  server.send(200, "text/csv", csv);
}