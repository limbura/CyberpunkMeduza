///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Киберпанк - Медуза - Пульт //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#include "MeduzaRCSettings.h"			// Настройки устройства
#include "MeduzaRCRadio.h"				// Радиосвязь NRF24
#include <StringUtils.h>                // Оптимальная работа со строками
#include <buildTime.h>					// Вывод и парсинг даты-времени компиляции
#include <SimpleSerialPrint.h>			// Макросы быстрого вывода информации в Serial
#include <Watchdog.h>					// Вотчдог
#include <TonTimer.h>					// Таймер
#include <AsyncStream.h>				// Асинхронное чтение из Serial
#include <GyverJoy.h>					// Джойстик

// Глобальные переменные ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool rebootCmd = false;														// Команда принудительной перезагрузки Arduino
AsyncStream<SERIAL_CMD_MAX_LENGTH> asyncSerial(&Serial, '\n');				// Команды от ПК - объект для асинхронной работы с Serial. Конец команды - символ конца строки
Watchdog watchdog;                                  						// Вотчдог
GyverJoy jx(JOY_PIN_X);														// Джойстик X
GyverJoy jy(JOY_PIN_Y);														// Джойстик Y

RadioCommand command{0};													// Команды управления на медузу

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ЗАПУСК //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void setup(void) {

	watchdog.enable(Watchdog::TIMEOUT_8S);		  	// Вотчдог 8c на случай зависания при запуске об-ия
	Serial.begin(SERIAL_SPEED);						// Serial

	// Приветствие пользователю в Serial
	#pragma region Hellow
		ENTER;
		Serial.println(F("//////////////////////////////////////////////////////////////////////////////"));
		Serial.println(F("Пульт управления робота-медузы на ПРИ Cyberpunk."));
		Serial.println(F("(с) МГ НОЧНАЯ СТРАЖА и ДМИТРИЙ *ЕРЕСЬ* ЕРИСОВ, 2026-2027гг."));
		Serial.print(F("Дата компиляции: "));
		Serial.print(BUILD_YEAR);
		Serial.print(".");
		Serial.print(BUILD_MONTH);
		Serial.print(".");
		Serial.print(BUILD_DAY);
		Serial.print(" ");
		Serial.print(BUILD_HOUR);
		Serial.print(":");
		Serial.print(BUILD_MIN);
		Serial.print(":");
		Serial.println(BUILD_SEC);
		Serial.println();
	#pragma endregion

	// Конфигурация пинов
	pinMode(LED_PIN_RUN, OUTPUT);
	pinMode(LED_PIN_LINK, OUTPUT);
	pinMode(LED_PIN_WRN, OUTPUT);
	pinMode(LED_PIN_ERR, OUTPUT);
	digitalWrite(LED_PIN_RUN, false);
	digitalWrite(LED_PIN_LINK, false);
	digitalWrite(LED_PIN_WRN, false);
	digitalWrite(LED_PIN_ERR, false);

	pinMode(JOY_PIN_BTN, INPUT_PULLUP);
	pinMode(BTN_PIN_1, INPUT_PULLUP);
	pinMode(BTN_PIN_2, INPUT_PULLUP);
	pinMode(BTN_PIN_3, INPUT_PULLUP);
	pinMode(BTN_PIN_4, INPUT_PULLUP);

	// Джойстик
	// jx.invert(true);  					// Инвертировать
    jx.calibrate();         				// Калибровка нуля при запуске
    jx.deadzone(JOY_DEADZONE);				// Мёртвая зона
    jx.exponent(GJ_CUBIC);  				// Экспонента для плавности
	// jy.invert(true);  					// Инвертировать
    jy.calibrate();         				// Калибровка нуля при запуске
    jy.deadzone(JOY_DEADZONE);  			// Мёртвая зона
    jy.exponent(GJ_CUBIC);  				// Экспонента для плавности

	// Радио
	radioInit();

	// Вотчдог 1c
	watchdog.enable(Watchdog::TIMEOUT_1S);

	// Запуск завершен
	digitalWrite(LED_PIN_RUN, true);
	PRINTL("======= Запуск завершен ======= ");
	ENTER;

}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ГЛАВНЫЙ ЦИКЛ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void loop(void) {

	// Радиосвязь -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	RadioStatus _status{0};						// Статус от медузы
	bool _linkOk = radioProcessing(command, status);

	// Появление и пропажа связи
	static bool prevLinkOk = false;
	if (_linkOk && !prevLinkOk) {
		// Связь появилась
		digitalWrite(LED_PIN_LINK, true);		// Включение светодиода связи
	}
		if (!_linkOk && prevLinkOk) {
		// Связь появилась
		digitalWrite(LED_PIN_LINK, true);		// Включение светодиода связи
	}
	prevLinkOk = _linkOk;

	// Управление -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	
	// Джойстик

	static int16_t x = 0;
	if (jx.tick()) {
		x = jx.value();
	}
	static int16_t y = 0;
	if (jy.tick()) {
		y = jy.value();
	}

	// Игнорирование физических мертвых зон в крайних положениях
	if (x >= JOY_MAX_VAL) {
		x = 255;
	}
	if (x <= -JOY_MAX_VAL) {
		x = -255;
	}
	if (y >= JOY_MAX_VAL) {
		y = 255;
	}
	if (y <= -JOY_MAX_VAL) {
		y = -255;
	}

	// Вывод состояния джойстика
	static int16_t prevX = 0, prevY = 0;
	if (x != prevX || y != prevY) {
		// Значения изменились
		PRINTL4(F("x = "), x, F(", y = "), y);
	}
	prevX = x;
	prevY = y;

	// Задание скорости
	command.speed = y;

	// Кнопки
	if (!digitalRead(JOY_PIN_BTN)) {
		// Кнопка нажата
		
	}
	
	// Ручное управление с Serial -------------------------------------------------------------------------------------------------------------------------------------------------------------
	if (asyncSerial.available()) {
		// Прочитана новая команда из Serial
		// Обработка команды
		su::Text _cmdString(asyncSerial.buf);											// Передать введенную команду в объект su::Text
		ENTER;
		Serial.print(F(" > "));
		PRINTL_DATA(_cmdString);														// Вывести введенную команду для истории в терминале
		ENTER;
		su::Text _cmd[SERIAL_CMD_MAX_COUNT];											// Массив команды и ее аргументов
		_cmdString.split(_cmd,SERIAL_CMD_MAX_COUNT,SERIAL_CMD_DIVIDER);					// Разделение строки на подстроки и определение их количества, строка переносится в ячейки массива _cmd
		// Сопоставление команд с известными
		if (_cmd[0] == "test") {	
			// Тест
			// audioPlay(AudioTrack::obstacle);
			PRINTL("Выполнено.");
		}
	}

	// Сброс вотчдог и намеренная перезагрузка ------------------------------------------------------------------------------------------------------------------------------------------------
	static TonTimer rebootTimer;
	// перезагрузка по отсутствию связи на пульте выкл rebootTimer.Parameters(!_linkOk,NO_LINK_REBOOT_TIMEOUT,TimeFormat::Seconds);
	static bool sendInfoMessage = false;
	if (!rebootTimer.Q() && !rebootCmd) {
		watchdog.reset();	// Сброс вотчдога выполняется только если не требуется перезагрузка из-за отсутствию связи или принудительно по команде
	}
	else if (!sendInfoMessage) {
		sendInfoMessage = true;
		PGM_P divider = PSTR("------------------------------------");
		Serial.println();
		FPRINTL(divider);
		Serial.println(F("ПЕРЕЗАГРУЗКА ПО КОМАНДЕ ИЛИ ОТСУТСТВИЮ СВЯЗИ"));
		FPRINTL(divider);
	}
}