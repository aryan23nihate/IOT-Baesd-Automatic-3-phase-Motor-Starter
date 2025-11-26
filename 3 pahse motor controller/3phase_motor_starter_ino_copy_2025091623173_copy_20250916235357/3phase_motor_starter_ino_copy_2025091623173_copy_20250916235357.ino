#include <HardwareSerial.h>

HardwareSerial sim900(1);

// Relay pins
const int RELAY_START = 26;
const int RELAY_STOP  = 27;

// Motor state
bool motorState = false;

// Authorized number (only last 10 digits check for reliability)
const String AUTH_LAST10 = "9518320740";  

// Relay timing
unsigned long relayTimer = 0;
bool relayActive = false;
int activeRelay = -1;

String smsLine = "";
String sender = "";

void setup() {
  pinMode(RELAY_START, OUTPUT);
  pinMode(RELAY_STOP, OUTPUT);
  digitalWrite(RELAY_START, HIGH);
  digitalWrite(RELAY_STOP, HIGH);

  Serial.begin(115200);
  sim900.begin(9600, SERIAL_8N1, 16, 17);
  
  delay(2000);
  sendAT("AT");
  sendAT("ATE0");
  sendAT("AT+CMGF=1");         
  sendAT("AT+CNMI=1,2,0,0,0"); 
  sendAT("AT+CMGD=1,4");

  Serial.println("System Ready!");
  sendSMS("+919518320740", "Motor GSM Control Ready");
}

void loop() {
  handleRelayPulse();

  while (sim900.available()) {
    char c = sim900.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (smsLine.length() > 0) {
        processLine(smsLine);
        smsLine = "";
      }
    } else {
      smsLine += c;
    }
  }
}

// ---------------- SMS Processing ----------------
void processLine(String line) {
  Serial.println(">> " + line);

  if (line.startsWith("+CMT:")) {
    int q1 = line.indexOf('"');
    int q2 = line.indexOf('"', q1+1);
    if (q1!=-1 && q2!=-1) {
      sender = line.substring(q1+1, q2);
      Serial.println("SMS Sender: " + sender);
    }
  } 
  else {
    if (sender.length() > 0) {
      String msg = line;
      msg.toUpperCase();

      // check authorization (last 10 digits only)
      if (sender.endsWith(AUTH_LAST10)) {
        processCommand(msg);
      } else {
        sendSMS(sender, "Access Denied");
      }
      sender = "";
    }
  }
}

void processCommand(String cmd) {
  if (cmd.indexOf("START")!=-1) {
    if (!motorState) {
      motorStart();
      sendSMS(sender, "Motor STARTED");
    } else sendSMS(sender, "Already RUNNING");
  }
  else if (cmd.indexOf("STOP")!=-1) {
    if (motorState) {
      motorStop();
      sendSMS(sender, "Motor STOPPED");
    } else sendSMS(sender, "Already STOPPED");
  }
  else if (cmd.indexOf("STATUS")!=-1) {
    sendSMS(sender, motorState ? "Motor RUNNING" : "Motor STOPPED");
  }
  else if (cmd.indexOf("HELP")!=-1) {
    sendSMS(sender, "Cmd: START, STOP, STATUS, HELP");
  }
  else {
    sendSMS(sender, "Invalid cmd");
  }
}

// ---------------- Motor Control ----------------
void motorStart() {
  digitalWrite(RELAY_START, LOW);
  relayActive = true;
  activeRelay = RELAY_START;
  relayTimer = millis();
  motorState = true;
}

void motorStop() {
  digitalWrite(RELAY_STOP, LOW);
  relayActive = true;
  activeRelay = RELAY_STOP;
  relayTimer = millis();
  motorState = false;
}

void handleRelayPulse() {
  if (relayActive && millis() - relayTimer >= 1000) {
    digitalWrite(activeRelay, HIGH); 
    relayActive = false;
    activeRelay = -1;
    Serial.println("Relay released");
  }
}

// ---------------- GSM Helper ----------------
void sendAT(String cmd) {
  sim900.println(cmd);
  delay(500);
  while (sim900.available()) Serial.write(sim900.read());
}

void sendSMS(String num, String txt) {
  sim900.print("AT+CMGS=\"");
  sim900.print(num);
  sim900.println("\"");
  delay(500);
  sim900.print(txt);
  delay(200);
  sim900.write(26); // Ctrl+Z
  delay(3000);
}
