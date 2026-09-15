///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Киберпанк - Медуза - Пульт - Радиосвязь RF24 //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef MeduzaRCRadio_h
#define MeduzaRCRadio_h

#include "MeduzaRCSettings.h"       								// Настройки
#include <RF24.h>						                            // RF24
//#include <BitOperations.h>                                     	// Упаковка bool в byte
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
RadioStatus radioStatus{0};											// Последний принятый статус

struct RadioCommand {												// Команда от пульта медузе
	int16_t speed;													// Скорость от -255 до 255, 0 - остановка
	uint8_t buttons;												// Состояние кнопок управления
};
RadioCommand radioCommand{0};										// Команда, которую сейчас требуется передавать

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ФУНКЦИИ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Инициализация
void radioInit() {

	// Запуск модуля
    Serial.print(F("radioInit: инициализация RF24... "));
    while (!radio.begin(RADIO_PIN_CE, RADIO_PIN_CS)) {  // Запуск RF24
        digitalWrite(LED_PIN_ERR,true);					// Вкл светодиод ошибки
		ENTER;
        Serial.println(F("radioInit: ошибка: RF24 не отвечает."));
        Serial.println(F("radioInit: пробую снова через секунду... "));
        ENTER;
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
    radio.openWritingPipe(RADIO_DEVICE_ADDR);  			// Открыть трубу 0 для записи по адресу контроллера медузы
    radio.stopListening();								// Перевести RF24 в режим передачи

	// Информация о выбранном канале в Serial
    PRINT(" Канал: ");
    PRINTL_DATA(RADIO_DEVICE_CHANNEL);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Работа радиосвязи, вызывать каждый цикл
// Возвращает TRUE когда есть связь с медузой, записывает полученные в ответ status
bool radioProcessing(RadioStatus& status) {

	static bool linkOk = false;					// Связь есть
	bool _dataReceived = false;					// Принят ACK Payload корректной длины

	// Периодическая отправка команды и чтение статуса
	static TonTimer communicationTimer;
	static bool communicationTimerReset = false;
	communicationTimer.Parameters(!communicationTimerReset, RADIO_COMMUNICATION_PERIOD, TimeFormat::Miliseconds);
	communicationTimerReset = false;
	if (communicationTimer.Q()) {
		// Очередной сеанс связи наступил

		communicationTimerReset = true;

		static bool notSentReported = false;	// Сообщение в Serial об отсутствии ACK уже было отправлено (спам фильтр при отсутствии связи)

		// Отправка команд
		RadioCommand _command{0};
		if (linkOk) {
			// Отправлять реальные команды только когда есть связь чтобы избежать неконтроллируемого движения
			_command = radioCommand;
		}
		bool _dataSent = radio.write(&_command, sizeof(_command));

		// Сообщение о неуспешной отправке
		if (!_dataSent) {
			// Не было получено подтверждение доставки за установленное число попыток
			if (!notSentReported) {
				// Это не повторное сообщение о неуспешной отправке
				DEBUG_1_PRINTL("radioProcessing: подтверждение доставки не получено за указанное число попыток.");
				notSentReported = true;
			}
		}

		// Чтение статуса
		if (_dataSent) {
			// Команда была успешно доставлена, о чем пришел ACK, в котором также ожидается ACK Payload со статусом
			notSentReported = false;
			if (radio.isAckPayloadAvailable()) {
				// ACK Payload получен
				// Проверить корректность длины пакета
				uint8_t _statusByte = 0;
				uint8_t _ackPayloadSize = radio.getDynamicPayloadSize();
				if (_ackPayloadSize == sizeof(_statusByte)) {
					// Корректное число байт
					_dataReceived = true;
					// Прочитать пакет
					radio.read(&_statusByte, sizeof(_statusByte));
					// Распаковать
					radioStatus.bit0 = bitRead(_statusByte, 0);
					radioStatus.bit1 = bitRead(_statusByte, 1);
					radioStatus.bit2 = bitRead(_statusByte, 2);
					radioStatus.bit3 = bitRead(_statusByte, 3);
					radioStatus.bit4 = bitRead(_statusByte, 4);
					radioStatus.bit5 = bitRead(_statusByte, 5);
					radioStatus.bit6 = bitRead(_statusByte, 6);
					radioStatus.bit7 = bitRead(_statusByte, 7);
				}
				else {
					// Принят пакет неправильной длины
					// При 0 библиотека уже очистила RX FIFO. Если нет, очистить принудительно чтобы в следующий раз не считать снова тот же из буфера
					if (_ackPayloadSize > 0) {
						uint8_t _discard[32];
						radio.read(_discard, _ackPayloadSize);
					}
					DEBUG_1_PRINTL("radioProcessing: получен ACK Payload некорректного размера, пакет проигнорирован.");
				}
			}
			else {
				// Команда была успешно доставлена, о чем пришел ACK, однако в нем нет ACK Payload
				DEBUG_1_PRINTL("radioProcessing: команда успешно доставлена, но в ACK отсутствует ACK Payload");
			}
		}

	}

	// Диагностика связи
	if (_dataReceived) {
		linkOk = true;
	}
	static TonTimer linkTimer;
	linkTimer.Parameters(!_dataReceived, RADIO_LINK_TIMEOUT, TimeFormat::Seconds);
	if (linkTimer.Q()) {
		// Ни один правильный ACK Payload после успешной отправки не был получен в течении установленного периода
		linkOk = false;
	}

	// Вывод status
	if (linkOk) {
		status = radioStatus;
	}
	else {
		status = RadioStatus{0};
	}

	return linkOk;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Записать команду для отправки
void radioSetCommand(const int16_t& speed, const uint8_t& buttons) {
	radioCommand.speed = speed;
	radioCommand.buttons = buttons; 
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif // MeduzaRCRadio_h
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////