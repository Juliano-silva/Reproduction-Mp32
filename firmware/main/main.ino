// Bibliotecas

#include <Arduino.h>
#include "pins.ino"
#include <Wire.h>
#include <BluetoothA2DPSink.h> // Biblioteca resposavel pelas funções nas músicas 
#include <esp_avrc_api.h>
#include <ESP_I2S.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET // Está em -1 para dizer que não tem um pino de reset
);

I2SClass i2s;

BluetoothA2DPSink a2dp_sink(i2s);

// =================================================
// INFORMACOES DA MUSICA
// =================================================

char musicTitle[100] = "Aguardando musica";
char musicArtist[70] = "Desconhecido";
char musicAlbum[70] = "Sem Album";

uint32_t durationMs = 0;
uint32_t positionMs = 0;
unsigned long lastPositionUpdate = 0;

bool bluetoothConnected = false;
bool isPlaying = false; 
bool metadataReceived = false;
bool oledAvailable = false;

int bluetoothPinCode = 0;

// Criando Estrutura do Botão 

struct Button {
  uint8_t pin; // Definindo o pino
  bool ultimaLeitura; // Ultima leitura para verificar quando mudar
  bool estado; // Estado atual do Botão
  unsigned long lastUpdate; // Ultima vez que ele Atualizou
};

Button playButton = {PAUSE_BUTTON_PIN, HIGH, HIGH, 0};
Button nextButton = {NEXT_BUTTON_PIN, HIGH, HIGH, 0};
Button prevButton = {PREV_BUTTON_PIN, HIGH, HIGH, 0};


// Valores do Potenciometro para a Leitura
int lastVolume = -1;
unsigned long lastVolumeRead = 0;
unsigned long lastDisplayUpdate = 0;


// Função para Quando o Botão for preencionado ele mudar o estado
bool buttonPressed(Button &button) {

  bool reading = digitalRead(button.pin);

  if (reading != button.ultimaLeitura) {
    button.lastUpdate = millis();
    button.ultimaLeitura = reading;
  }

  if (millis() - button.lastUpdate >= 50) {

    if (reading != button.estado) {

      button.estado = reading;

      if (button.estado == LOW) {
        return true;
      }
    }
  }

  return false;
}

// =================================================
// FORMATAR TEMPO
// =================================================

void formatTime(
  uint32_t milliseconds,
  char *buffer,
  size_t size
) {
  uint32_t seconds = milliseconds / 1000;

  snprintf(
    buffer,
    size,
    "%02lu:%02lu",
    (unsigned long)(seconds / 60),
    (unsigned long)(seconds % 60)
  );
}

// METADADOS BLUETOOTH AVRCP
// Essa é a parte mais importante do projeto é aqui que ele faz a comunicação com o Python
// me retornando todas as informações

void metadataCallback(uint8_t id, const uint8_t *text) {
  if (text == nullptr) return;

  const char *value = (const char *)text;

  metadataReceived = true;
  Serial.printf("Metadata recebida: %s\n",value);

  switch (id) {

    case ESP_AVRC_MD_ATTR_TITLE:

      if (value[0] != '\0') {
        strncpy(
          musicTitle,
          value,
          sizeof(musicTitle) - 1
        );

        musicTitle[sizeof(musicTitle) - 1] = '\0';
      }

      break;

    case ESP_AVRC_MD_ATTR_ARTIST:

      if (value[0] != '\0') {
        strncpy(
          musicArtist,
          value,
          sizeof(musicArtist) - 1
        );

        musicArtist[sizeof(musicArtist) - 1] = '\0';
      }

      break;

    case ESP_AVRC_MD_ATTR_ALBUM:

      if (value[0] != '\0') {
        strncpy(
          musicAlbum,
          value,
          sizeof(musicAlbum) - 1
        );

        musicAlbum[sizeof(musicAlbum) - 1] = '\0';
      }

      break;

    case ESP_AVRC_MD_ATTR_PLAYING_TIME:

      durationMs = strtoul(value, nullptr, 10);

      break;
  }
}

// ESTADO DA REPRODUCAO e as Mudaças que o botão pode fazer 
// esses aqui em baixo são apenas para o botão de Play/Pause
void playbackCallback(esp_avrc_playback_stat_t status) {

  switch (status) {

    case ESP_AVRC_PLAYBACK_PLAYING:

      isPlaying = true;
      lastPositionUpdate = millis();
      Serial.println("Musica reproduzindo");

      break;

    case ESP_AVRC_PLAYBACK_PAUSED:

      isPlaying = false;
      lastPositionUpdate = 0;
      Serial.println("Musica pausada");

      break;

    case ESP_AVRC_PLAYBACK_STOPPED:

      isPlaying = false;
      positionMs = 0;
      lastPositionUpdate = 0;

      Serial.println("Musica parada");

      break;

    default:
      break;
  }
}

// =================================================
// POSICAO DA MUSICA
// =================================================

void positionCallback(uint32_t position) {
  positionMs = position;
}

// =================================================
// CONEXAO BLUETOOTH
// =================================================

void connectionCallback(bool connected) {

  bluetoothConnected = connected;

  Serial.println(
    connected
      ? "Bluetooth conectado!"
      : "Bluetooth desconectado!"
  );

  if (connected) {

    metadataReceived = false;
    positionMs = 0;
    durationMs = 0;

    strcpy(musicTitle, "Aguardando musica");
    strcpy(musicArtist, "Desconhecido");

  } else {

    isPlaying = false;
    positionMs = 0;
    durationMs = 0;

    strcpy(musicTitle, "Aguardando musica");
    strcpy(musicArtist, "Desconhecido");

    musicAlbum[0] = '\0';
  }
}

// Aqui é como ficou desenhado o conteudo que aparecia no Display Oled

void updateDisplay() {

  if (!oledAvailable) return;

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  // CABECALHO

  display.setTextSize(1);

  display.setCursor(0, 0);
  display.print("ESP32 MUSIC PLAYER");

  display.setCursor(111, 0);
  display.print(bluetoothConnected ? "BT" : "--");

  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  // TITULO

  display.setCursor(0, 14);
  display.print("Musica:");

  display.setCursor(0, 24);
  char displayTitle[22];
  if (strlen(musicTitle) > 18) {
    strncpy(displayTitle, musicTitle, 15);
    displayTitle[15] = '\0';
    strcat(displayTitle, "...");
  } else {
    strcpy(displayTitle, musicTitle);
  }
  display.print(displayTitle);

  // ARTISTA

  display.setCursor(0, 36);
  display.print("Artista:");

  display.setCursor(45, 36);
  char displayArtist[14];
  if (strlen(musicArtist) > 12) {
    strncpy(displayArtist, musicArtist, 9);
    displayArtist[9] = '\0';
    strcat(displayArtist, "...");
  } else {
    strcpy(displayArtist, musicArtist);
  }
  display.print(displayArtist);

  // TEMPO

  char current[12];
  char total[12];

  formatTime(positionMs, current, sizeof(current));
  formatTime(durationMs, total, sizeof(total));

  display.setCursor(0, 48);
  display.print(current);
  display.print(" / ");
  display.print(total);

  // STATUS

  display.setCursor(92, 48);
  display.print(isPlaying ? "PLAY" : "PAUSE");

  // BARRA DE PROGRESSO

  display.drawRect(0, 58, 128, 5, SSD1306_WHITE);

  if (durationMs > 0) {

    uint32_t progressWidth =
      ((uint64_t)positionMs * 126) / durationMs;

    if (progressWidth > 126) {
      progressWidth = 126;
    }

    display.fillRect(1,59,progressWidth,3,SSD1306_WHITE);
  }

  display.display();
}

// =================================================
// PLAY / PAUSE
// =================================================

void togglePlayback() {

  if (!bluetoothConnected) return;

  if (isPlaying) {

    a2dp_sink.pause();

    isPlaying = false;

    Serial.println("PAUSE solicitado");

  } else {

    a2dp_sink.play();

    isPlaying = true;

    Serial.println("PLAY solicitado");
  }
}

// =================================================
// PROXIMA MUSICA
// =================================================

void nextTrack() {

  if (!bluetoothConnected) return;

  a2dp_sink.next();

  Serial.println("Proxima musica");
}

// =================================================
// MUSICA ANTERIOR
// =================================================

void previousTrack() {

  if (!bluetoothConnected) return;

  a2dp_sink.previous();

  Serial.println("Musica anterior");
}

// =================================================
// CONTROLE DE VOLUME
// =================================================

void updateVolume() {

  if (millis() - lastVolumeRead < 200) return;

  lastVolumeRead = millis();

  int raw = analogRead(VOLUME_POT_PIN);

  int volume = map(raw, 0, 4095, 0, 127);

  volume = constrain(volume, 0, 127);

  if (lastVolume < 0 || abs(volume - lastVolume) >= 2) {

    lastVolume = volume;

    if (bluetoothConnected) {
      a2dp_sink.set_volume((uint8_t)volume);
    }

    Serial.printf("Volume: %d/127 (BT=%s)\\n", volume, bluetoothConnected ? "sim" : "nao");
  }
}

// =================================================
// SETUP
// =================================================

void setup() {

  Serial.begin(115200);

  delay(500);


  Serial.println();
  Serial.println("================================");
  Serial.println(" Reproduction32 ");
  Serial.println("INICIALIZANDO...");
  Serial.println("================================");

  // -----------------------------------------------
  // BOTOES
  // -----------------------------------------------

  pinMode(PAUSE_BUTTON_PIN, INPUT_PULLUP);
  pinMode(NEXT_BUTTON_PIN, INPUT_PULLUP);
  pinMode(PREV_BUTTON_PIN, INPUT_PULLUP);

  // -----------------------------------------------
  // POTENCIOMETRO
  // -----------------------------------------------

  analogReadResolution(12);

  // -----------------------------------------------
  // OLED
  // -----------------------------------------------

  Wire.begin(OLED_SDA, OLED_SCL);
  delay(50);

  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    oledAvailable = true;
  } else if (display.begin(SSD1306_SWITCHCAPVCC, 0x3D)) {
    oledAvailable = true;
  }

  if (oledAvailable) {
    display.clearDisplay();

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(10, 25);
    display.println("Iniciando sistema...");

    display.display();
  }

  // -----------------------------------------------
  // I2S
  // -----------------------------------------------

  Serial.println("Configurando I2S...");

  i2s.setPins(
    I2S_BCLK,
    I2S_LRC,
    I2S_DOUT
  );

  bool i2sStarted = i2s.begin(
    I2S_MODE_STD,
    44100,
    I2S_DATA_BIT_WIDTH_16BIT,
    I2S_SLOT_MODE_STEREO,
    I2S_STD_SLOT_BOTH
  );

  if (!i2sStarted) {

    Serial.println("ERRO AO INICIAR I2S!");

    if (oledAvailable) {
      display.clearDisplay();
      display.setCursor(0, 25);
      display.println("ERRO I2S!");
      display.display();
    }

    while (true) {
      delay(1000);
    }
  }

  // -----------------------------------------------
  // CALLBACKS AVRCP
  // -----------------------------------------------

  a2dp_sink.set_avrc_metadata_attribute_mask(
    ESP_AVRC_MD_ATTR_TITLE |
    ESP_AVRC_MD_ATTR_ARTIST |
    ESP_AVRC_MD_ATTR_ALBUM |
    ESP_AVRC_MD_ATTR_PLAYING_TIME
  );

  a2dp_sink.set_avrc_metadata_callback(metadataCallback);
  a2dp_sink.set_avrc_rn_playstatus_callback(playbackCallback);
  a2dp_sink.set_avrc_rn_play_pos_callback(positionCallback,1);
  a2dp_sink.set_avrc_connection_state_callback(connectionCallback);

  Serial.println("Iniciando Bluetooth A2DP...");
  a2dp_sink.activate_pin_code(true);

  // O I2SClass sera utilizado como saida de audio.

  a2dp_sink.start("Reproduction32"); // Nome do nosso dispositivo
  Serial.println("Bluetooth aguardando conexao!");

}

// COMANDO SERIAL (META|titulo|artista|duracao_ms)

void handleSerialCommand(const String &command) {

  if (!command.startsWith("META|")) return;

  String payload = command.substring(5);

  int firstSep = payload.indexOf('|');
  int secondSep = payload.indexOf('|', firstSep + 1);

  String title = firstSep >= 0 ? payload.substring(0, firstSep) : payload;
  String artist = (firstSep >= 0 && secondSep >= 0) ? payload.substring(firstSep + 1, secondSep) : "Desconhecido";
  String duration = secondSep >= 0 ? payload.substring(secondSep + 1) : "0";

  if (title.length() == 0) title = "Sem titulo";
  if (artist.length() == 0) artist = "Desconhecido";

  strncpy(musicTitle, title.c_str(), sizeof(musicTitle) - 1);
  musicTitle[sizeof(musicTitle) - 1] = '\0';

  strncpy(musicArtist, artist.c_str(), sizeof(musicArtist) - 1);
  musicArtist[sizeof(musicArtist) - 1] = '\0';

  durationMs = (uint32_t)duration.toInt();
  positionMs = 0;
  isPlaying = true;

  Serial.printf("Serial metadata: %s - %s\n", musicTitle, musicArtist);
}

// =================================================
// LOOP
// =================================================

void loop() {
  while (Serial.available()) {
    static String serialBuffer;
    char c = (char)Serial.read();

    if (c == '\n') {

      serialBuffer.trim();

      if (serialBuffer.length() > 0) {handleSerialCommand(serialBuffer);}
      serialBuffer = "";

    } else if (c != '\r') {

      serialBuffer += c;
    }
  }

  // PLAY / PAUSE
  if (buttonPressed(playButton)) {togglePlayback();}

  // PROXIMA FAIXA

  if (buttonPressed(nextButton)) {nextTrack();}

  // FAIXA ANTERIOR
  if (buttonPressed(prevButton)) {previousTrack();}

  // VOLUME

  updateVolume();

  // POSICAO LOCAL DA MUSICA

  if (isPlaying && durationMs > 0 && lastPositionUpdate > 0) {
    unsigned long now = millis();

    if (now - lastPositionUpdate >= 1000) {

      positionMs += (uint32_t)(now - lastPositionUpdate);

      if (positionMs > durationMs) {
        positionMs = durationMs;
      }

      lastPositionUpdate = now;
    }
  }
  // OLED

  if (millis() - lastDisplayUpdate >= 500) {
    lastDisplayUpdate = millis();
    updateDisplay();
  }

  delay(5);
}
