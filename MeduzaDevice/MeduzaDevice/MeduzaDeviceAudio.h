///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Киберпанк - Медуза - Контроллер - Аудио DFPlayer mini //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef MeduzaDeviceAudio_h
#define MeduzaDeviceAudio_h

#include "MeduzaDeviceSettings.h"       							// Настройки
#include <DFRobotDFPlayerMini.h>									// Аудио плеер DfPlayer mini
#include <SoftwareSerial.h>											// Софтвеерный UART для общения с DFPlayer (так как единственный аппаратный используется для RF24)
#include <SimpleSerialPrint.h>										// Для диагностики

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ОБЪЯВЛЕНИЯ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SoftwareSerial audioSerial(AUDIO_PIN_RX, AUDIO_PIN_TX);   			// Софтовый UART для аудио плеера
DFRobotDFPlayerMini audio;                              			// Аудиоплеер

byte audioVolume = AUDIO_MAX_VOLUME;								// Текущая требуемая громкость аудио плеера

enum class AudioTrack : uint8_t {									// Треки используемые медузой
    initOk = 1,														// "Инициализация успешна"
    initNotOk = 2,													// "Ошибка при инициализации"
    initErrRadio = 3,												// "Ошибка инициализации радиомодуля RF24"
    noLink = 4,														// "Пропала связь с пультом"
    linkOk = 5,														// "Появилась связь с пультом"
    reboot = 6,														// "Перезагрузка"
    test = 7,														// Тестовая фраза/песня для проверки
    motorOverload = 8,												// "Перегрузка мотора"
    obstacle = 9													// "Препятствие на пути"
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ФУНКЦИИ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Диагностика аудио в serial: расшифровка и вывод на ПК сообщений от DFPlayer
void audioPrintDetail(uint8_t type, int value) {
	PRINT("audioPrintDetail: ");
	switch (type)
	{
	case TimeOut:
		Serial.println(F("Таймаут."));
		break;
	case WrongStack:
		Serial.println(F("Stack Wrong."));
		break;
	case DFPlayerCardInserted:
		Serial.println(F("Вставлена карта памяти."));
		break;
	case DFPlayerCardRemoved:
		Serial.println(F("Вытащена карта памяти."));
		break;
	case DFPlayerCardOnline:
		Serial.println(F("Карта памяти онлайн."));
		break;
	case DFPlayerUSBInserted:
		Serial.println("Вставлен USB-накопитель.");
		break;
	case DFPlayerUSBRemoved:
		Serial.println("Вытащен USB-накопитель.");
		break;
	case DFPlayerPlayFinished:
		Serial.print(F("Трек №: "));
		Serial.print(value);
		Serial.println(F(", воспроизведение завершено."));
		break;
	case DFPlayerError:
		Serial.print(F("Ошибка: "));
		switch (value)
		{
		case Busy:
			Serial.println(F("карта памяти не обнаружена."));
			break;
		case Sleeping:
			Serial.println(F("спящий режим."));
			break;
		case SerialWrongStack:
			Serial.println(F("get Wrong Stack."));
			break;
		case CheckSumNotMatch:
			Serial.println(F("check Sum Not Match."));
			break;
		case FileIndexOut:
			Serial.println(F("индекс файла за пределами возможных значений."));
			break;
		case FileMismatch:
			Serial.println(F("файл не найден."));
			break;
		case Advertise:
			Serial.println(F("в прерывании воспроизведения вставкой."));
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Передает в serial все сообщения от DFPlayer
// Вызывать каждый цикл или когда диагностика включена
void audioDeug() {
	if (audio.available()) {
		audioPrintDetail(audio.readType(), audio.read());  //Print the detail message from DFPlayer to handle different errors and states
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Инициализация
void audioInit() {
    audioSerial.begin(9600);                          	// Софтверный UART для общения с плеером, работает на 9600 в примерах, скорость оставлена без изменений
    Serial.print(F("audioInit: Инициализация DFPlayer... Может идти 3-5 секунд. "));
    while (!audio.begin(audioSerial, true, true)) {   	// Инициализация плеера, isACK = true, doReset = true
        digitalWrite(LED_PIN_ERR,true);					// Вкл светодиод ошибки
        Serial.println(F("audioInit: ошибка инициализации:"));
        Serial.println(F("audioInit: 1. Проверь соединение плеера и Arduino."));
        Serial.println(F("audioInit: 2. Проверь, вставлена ли SD-карта."));
        if (audio.available()) {
            audioPrintDetail(audio.readType(), audio.read());  //Print the detail message from DFPlayer to handle different errors and states.
        }
        Serial.println(F("audioInit: новая попытка..."));
        ENTER;
        delay(1000);
        audioSerial.begin(9600);                   		// Переинициализация софтверного UART
    }
    audio.volume(audioVolume);
    audio.setTimeOut(500);                         		// Set serial communictaion time out 500ms
    audio.outputSetting(true, 31);                 		// Встроенный усилитель включить, усиление максимальное
    audio.enableDAC();                             		// Включить ЦАП для использования выхода AUX (по умолчанию вкл, на на всякий случай)
    audio.outputDevice(DFPLAYER_DEVICE_SD);        		// Источник - SD-карта
    audio.stop();
    audio.disableLoopAll();
    audio.disableLoop();
    PRINT("audioInit: ОК. ");
    digitalWrite(LED_PIN_ERR,false);					// Выкл светодиод ошибки
    PRINT("audioInit: громкость (макс 30): ");
    PRINTL_DATA(audioVolume);
    audioDeug();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Воспроизвести трек
void audioPlay(AudioTrack track) {
	audio.playFolder(AUDIO_FOLDER, (uint8_t)track);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Остановить воспроизведение
void audioStop() {
	audio.stop();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif // MeduzaDeviceAudio_h
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* Примеры команд DFPlayer
  //----Set different EQ----
  //  myDFPlayer.EQ(DFPLAYER_EQ_NORMAL);
  //  myDFPlayer.EQ(DFPLAYER_EQ_POP);
  //  myDFPlayer.EQ(DFPLAYER_EQ_ROCK);
  //  myDFPlayer.EQ(DFPLAYER_EQ_JAZZ);
  //  myDFPlayer.EQ(DFPLAYER_EQ_CLASSIC);
  //  myDFPlayer.EQ(DFPLAYER_EQ_BASS);

  //----Set device we use SD as default----
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_U_DISK);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_SD);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_AUX);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_SLEEP);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_FLASH);

  //----Mp3 control----
  //  myDFPlayer.sleep();     //sleep
  //  myDFPlayer.reset();     //Reset the module
  //  myDFPlayer.enableDAC();  //Enable On-chip DAC
  //  myDFPlayer.disableDAC();  //Disable On-chip DAC
  //  myDFPlayer.outputSetting(true, 15); //output setting, enable the output and set the gain to 15
*/