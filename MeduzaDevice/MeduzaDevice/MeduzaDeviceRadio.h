///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Киберпанк - Медуза - Контроллер - Радиосвязь RF24 //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef MeduzaDeviceRadio_h
#define MeduzaDeviceRadio_h

#include "MeduzaDeviceSettings.h"       							// Настройки
#include "MeduzaDeviceAudio.h"                                      // Для голосового информирования при запуске
#include <RF24.h>						                            // RF24
#include <BitOperations.h>                                          // Упаковка bool в byte
#include <TonTimer.h>												// Таймер
#include "SimpleSerialPrint.h"										// Диагностика

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ОБЪЯВЛЕНИЯ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RF24 radio;             											// Радиомодуль RF24

struct RadioStatus {                                            	// Статус от медузы к пульту
    bool bit7;
    bool bit6;
    bool bit5;
    bool bit4;
    bool bit3;
    bool bit2;
    bool bit1;
    bool bit0;
};
RadioStatus radioStatus{0};											// Статус, который сейчас требуется передавать

struct RadioCommand {												// Команда от пульта медузе
	int16_t speed;													// Скорость от -255 до 255, 0 - остановка
	uint8_t buttons;												// Состояние кнопок управления
};
RadioCommand radioCommand{0};										// Последняя принятая команда управления

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ФУНКЦИИ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Инициализация
void radioInit() {

	// Запуск модуля
    Serial.print(F("radioInit: инициализация RF24... "));
    while (!radio.begin(RADIO_PIN_CE, RADIO_PIN_CS)) {  // Запуск RF24
        digitalWrite(LED_PIN_ERR,true);					// Вкл светодиод ошибки
        Serial.println(F("radioInit: ошибка: RF24 не отвечает."));
        Serial.println(F("radioInit: пробую снова через секунду... "));
        ENTER;
        // Голосовое информирование об ошибке запуска радиомодуля
        audioPlay(AudioTrack::initErrRadio);
        delay(1000);
    }
    PRINT("ОК.");
    digitalWrite(LED_PIN_ERR,false);					// Выкл светодиод ошибки
    

	// Задать настройки
	radio.setDataRate(RF24_250KBPS);              		// Скорость передачи данных - минимальная
	radio.setPALevel(RF24_PA_MAX, true);                // Мощность передатчика максимум, усилитель - включить
	radio.setCRCLength(RF24_CRC_16);					// Длина CRC - максимум
	radio.setRetries(5,5);                        		// Задержка между повторными попытками отправки, число попыток до ошибки доставки (чем больше тем на дольше блокируется программа!)
	radio.setChannel(RADIO_DEVICE_CHANNEL);             // Установить частотный канал
	radio.setAddressWidth(5);							// Длина адреса устройств - максимальная, 5 байт
    radio.setAutoAck(true);						  		// Автоматическое подтверждение доставки - включить
	radio.enableAckPayload();                     		// Включить телеметрию в ACK-сообщениях
    radio.openReadingPipe(1, RADIO_DEVICE_ADDR);  		// Открыть трубу 1 для чтения по адресу этого устройства

	// Инициализировать первый ACK Payload
	uint8_t _status = 0;
	radio.writeAckPayload(1, &_status, sizeof(_status));

	// Перевести RF24 в режим приема
    radio.startListening();

	// Информация о выбраном канале в Serial
    PRINT(" Канал: ");
    PRINTL_DATA(RADIO_DEVICE_CHANNEL);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Работа радиосвязи, вызывать каждый цикл
// Возвращает TRUE когда есть связт с пультом, записывает полученные command
bool radioProcessing(RadioCommand& command) {

	// Получение команды и отправка статуса
	bool _dataReceived = false;
	if (radio.available()) {			// RF24 имеет буфер из 3 пакетов. Если пакеты приходят быстрее чем принимающая сторона их читает, буфер может заполнится. Подумать о замене if на while чтобы вычитывать все

        // Получены данные по радио
        // DEBUG_2_PRINT("radioProcessing: принят пакет ");
		uint8_t _payloadSize = radio.getDynamicPayloadSize();
		// DEBUG_2_PRINT_DATA(_payloadSize);
		// DEBUG_2_PRINT(" байт. ");
		
		// Проверить корректность длины пакета
		if (_payloadSize == sizeof(RadioCommand)) {
			// Корректное число байт
			_dataReceived = true;
			// Прочитать пакет
			radio.read(&radioCommand, sizeof(radioCommand));
			// DEBUG_2_PRINTL4(F("speed = "), radioCommand.speed, F(", buttons = "), radioCommand.buttons);
			// Упаковать RadioStatus в byte
			uint8_t _statusByte = PackBits(
				radioStatus.bit7, 
				radioStatus.bit6, 
				radioStatus.bit5, 
				radioStatus.bit4, 
				radioStatus.bit3, 
				radioStatus.bit2, 
				radioStatus.bit1, 
				radioStatus.bit0
			);
			// Отправить ответ - записать телеметрию в трубу 1, открытую для чтения по адресу deviceID
			if (radio.writeAckPayload(1, &_statusByte, sizeof(_statusByte))) {
				// Успешная запись ack payload
				// DEBUG_2_PRINTL2(F("radioProcessing: записан Ack Payload = "), _statusByte);
			}
			else {
				// Не удалось записать ack payload - буфер из 3 ack payload переполнен или не включен ack payloads
				DEBUG_1_PRINTL2(F("radioProcessing: не удалось записать Ack Payload = "), _statusByte);
			}
		}
		else {
			// Принят пакет неправильной длины
			// Прочитать пакет чтобы он удалился из буфера и не читался в следующий раз снова
			if (_payloadSize > 0) {
				uint8_t _discard[32];
				radio.read(_discard, _payloadSize);
			}
			DEBUG_1_PRINTL("radioProcessing: некорректный размер, пакет проигнорирован.");
		}
	}

	// Диагностика связи
	static bool linkOk = false;
	if (_dataReceived) {
		linkOk = true;
	}
	static TonTimer linkTimer;
	linkTimer.Parameters(!_dataReceived, RADIO_LINK_TIMEOUT, TimeFormat::Seconds);
	if (linkTimer.Q()) {
		// Ни один пакет не был получен в течении установленного периода
		linkOk = false;
	}

	// Вывод command
	if (linkOk) {
		command = radioCommand;
	}
	else {
		command.speed = 0;
		command.buttons = 0;
	}

	return linkOk;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Записать статус для отправки
void radioSetStatus(const RadioStatus& status) {
	radioStatus = status;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif // MeduzaDeviceRadio_h
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////