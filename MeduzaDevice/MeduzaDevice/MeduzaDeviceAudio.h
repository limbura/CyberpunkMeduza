///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Киберпанк - Медуза - Контроллер - Аудио DFPlayer mini //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef MeduzaDeviceAudio_h
#define MeduzaDeviceAudio_h

#include "MeduzaDeviceSettings.h"       							// Настройки
#include <DFRobotDFPlayerMini.h>									// Аудио плеер DfPlayer mini
#include <SoftwareSerial.h>											// Софтвеерный UART для общения с DFPlayer (так как единственный аппаратный используется для USB ПК)
#include <SimpleSerialPrint.h>										// Для диагностики
#include <TonTimer.h>												// Таймер

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ОБЪЯВЛЕНИЯ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SoftwareSerial 		audioSerial(AUDIO_PIN_RX, AUDIO_PIN_TX);   		// Софтовый UART для аудио плеера
DFRobotDFPlayerMini audio;                              			// Аудиоплеер

byte 				audioVolume 				= AUDIO_MAX_VOLUME;	// Текущая требуемая громкость аудио плеера
AudioTrack 			audioCurrentTrack 			= AudioTrack::none;	// Воспроизводимый сейчас трек. none - ничего не воспроизводится
bool 				audioResetPlayTimeoutTimer 	= false;			// Импульс сброса таймера воспроизведения при смене треков

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ФУНКЦИИ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Диагностика аудио в serial: расшифровка и вывод на ПК сообщений от DFPlayer
void audioPrintReceivedMes(uint8_t type, int value) {
	PRINT("audioPrintReceivedMes: ");
	switch (type) {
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
		switch (value) {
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
            audioPrintReceivedMes(audio.readType(), audio.read());  //Print the detail message from DFPlayer to handle different errors and states.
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
	if (audio.available()) {
		// Вывести сообщение от плеера или библиотеки при наличии
    	audioPrintReceivedMes(audio.readType(), audio.read());
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Воспроизвести трек, возвращает true если команда отправлена, false если сейчас идет воспроизведение другого трека или запрошен недопустимый трек №0
bool audioPlay(AudioTrack track) {
	if (audioCurrentTrack != AudioTrack::none) return false;	// Защита от нового воспроизведения пока старое не завершилось
	if (track == AudioTrack::none) return false;				// Защита от воспроизведения трека 0
	audio.playFolder(AUDIO_FOLDER, (uint8_t)track);
	audioCurrentTrack = track;
	audioResetPlayTimeoutTimer = true;
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Остановить воспроизведение
void audioStop() {
	audio.stop();
	audioCurrentTrack = AudioTrack::none;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Трек который сейчас воспроизводится
AudioTrack audioGetCurrentTrack() {
	return audioCurrentTrack;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Идет ли сейчас воспроизведение трека
bool audioIsPlaying() {
	return audioCurrentTrack != AudioTrack::none;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Обработка аудио, вызывать каждый цикл
void audioProcessing() {

	if (audio.available()) {
		// Получено сообщение от плеера или событие ошибки библиотеки плеера

		uint8_t _mesType = audio.readType();
		uint16_t _mesData = audio.read();

		// Вывод диагностики
		#if ERES_LIB_LOG_LEVEL >= 1
			audioPrintReceivedMes(_mesType, _mesData);  //Print the detail message from DFPlayer to handle different errors and states
		#endif

		// Изменение текущего воспроизводимого трека на "никакой" когда воспроизведение завершилось или не может быть начато из-за ошибки
		switch (_mesType) {
		case DFPlayerPlayFinished:
			audioCurrentTrack = AudioTrack::none;
			break;
		// case TimeOut:
		// case WrongStack:
		case DFPlayerCardRemoved:
			audioCurrentTrack = AudioTrack::none;
			audio.stop();
			break;
		case DFPlayerError:
			switch (_mesData) {
			case Busy: // Реально это "карта памяти не обнаружена"
			case Sleeping:
			// case SerialWrongStack:
			// case CheckSumNotMatch:
			case FileIndexOut:
			case FileMismatch:
				audioCurrentTrack = AudioTrack::none;
				audio.stop();
				break;
			default:
				break;
			}
			break;
		default:
			break;
		}
	}

	// Ограничительный таймер - если завершение или невозможност воспроизведения не была обнаружена
	static TonTimer playTimeoutTimer;
	playTimeoutTimer.Parameters(
		(audioCurrentTrack != AudioTrack::none) && !audioResetPlayTimeoutTimer, 
		AUDIO_TRACK_MAX_TIME, 
		TimeFormat::Seconds
	);
	audioResetPlayTimeoutTimer = false;
	if (playTimeoutTimer.Q()) {
		PRINTL("audioProcessing: audioCurrentTrack сброшен на none по ограничительному таймеру!");
		audio.stop();
		audioCurrentTrack = AudioTrack::none;
	}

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