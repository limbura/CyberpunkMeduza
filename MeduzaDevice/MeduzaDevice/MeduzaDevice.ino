///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Киберпанк - Медуза - Контроллер //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// SD карта должна быть в FAT32, треки в формате mp3 точно работают (вроде wav тоже поддерживаются, но надо читать мануал и проверять)
// Файлы и папки должны начинаться с цифр. Конкретику см. в описании функций - некоторые названия должны состоять из двух цифр, некоторые трех, некоторых четырех
// 01, 001, 0001 является треком/папкой с номером "1"
// Также есть ограничение на количество папок и треков в папках - см. описание конкретных функций
// После цифр можно поставить пробел и затем писать любые символы для описания папки/трека, они не влияют на работу. Например 001 ХРЕНОТЕНЬ.mp3

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#include "MeduzaDeviceSettings.h"		// Настройки устройства
#include "MeduzaDeviceRGB.h"			// Подсветка светодиодной лентой RGB
#include "MeduzaDeviceAudio.h"			// Аудио DFPlayer
#include "MeduzaDeviceRadio.h"			// Радиосвязь NRF24
#include <StringUtils.h>                // Оптимальная работа со строками
#include <buildTime.h>					// Вывод и парсинг даты-времени компиляции
#include <BitOperations.h>				// Операции с битами
#include <SimpleSerialPrint.h>			// Макросы быстрого вывода информации в Serial
#include <Watchdog.h>					// Вотчдог
#include <TonTimer.h>					// Таймер
#include <AsyncStream.h>				// Асинхронное чтение из Serial
#include <GyverMotor2.h>				// Управление мотором

// Глобальные переменные ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------

GMotor2<DRIVER3WIRE> motor(MOTOR_PIN_L_PWM,MOTOR_PIN_R_PWM,MOTOR_PIN_EN);	// Объект управления мотором
bool rebootCmd = false;														// Команда принудительной перезагрузки Arduino
AsyncStream<SERIAL_CMD_MAX_LENGTH> asyncSerial(&Serial, '\n');				// Команды от ПК - объект для асинхронной работы с Serial. Конец команды - символ конца строки
Watchdog watchdog;                                  						// Вотчдог

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ЗАПУСК //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void setup(void) {

	watchdog.enable(Watchdog::TIMEOUT_8S);		  		// Вотчдог 8c на случай зависания при запуске об-ия
	Serial.begin(SERIAL_SPEED);							// Serial

	// Приветствие пользователю в Serial
	#pragma region Hello
		ENTER;
		Serial.println(F("//////////////////////////////////////////////////////////////////////////////"));
		Serial.println(F("Контроллер робота-медузы на ПРИ Cyberpunk."));
		Serial.println(F("(с) МГ НОЧНАЯ СТРАЖА и ДМИТРИЙ *ЕРЕСЬ* ЕРИСОВ, 2025-2027гг."));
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
	pinMode(LED_PIN_ERR, OUTPUT);
	digitalWrite(LED_PIN_RUN, false);
	digitalWrite(LED_PIN_LINK, false);
	digitalWrite(LED_PIN_ERR, false);
	pinMode(LIGHT_PIN, OUTPUT);
	digitalWrite(LIGHT_PIN, false);

	// Оборудование
	rgbInit();
	audioInit();
	radioInit();

	// Мотор
	//motor.setDeadtime(0);
	motor.setMinDuty(MOTOR_MIN_DUTY);					// Установить минимальное значение ШИМ ниже которого мотор не стартанет
	motor.setAccel(MOTOR_ACCEL_DEFAULT);				// Установить ускорение (резкость) разгона и торможения

	digitalWrite(LED_PIN_ERR,false);					// Выкл светодиод ошибки
	digitalWrite(LED_PIN_RUN, true);					// Вкл светодиод включенного состояния
	audioPlay(AudioTrack::initOk);						// Голосовое информирование об успешном запуске

	// Вотчдог 2c
	watchdog.enable(Watchdog::TIMEOUT_2S);				// Учесть время чтобы медуза успела озвучить фразу "выполняется перезагрузка"

	PRINTL("======= Запуск завершен ======= ");
	ENTER;

}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ГЛАВНЫЙ ЦИКЛ //
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void loop(void) {

	// Радиосвязь -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	
	RadioCommand _command;						// Команда от пульта
	bool _linkOk = radioProcessing(_command);

	// Появление и пропажа связи
	static bool prevLinkOk = false;
	if (_linkOk && !prevLinkOk) {
		// Связь появилась
		digitalWrite(LED_PIN_LINK, true);		// Включение светодиода связи
		audioPlay(AudioTrack::linkOk);			// Голосовое информирование
	}
		if (!_linkOk && prevLinkOk) {
		// Связь пропала
		digitalWrite(LED_PIN_LINK, false);		// Выключение светодиода связи
		audioPlay(AudioTrack::noLink);			// Голосовое информирование
	}
	prevLinkOk = _linkOk;

	// Аудио ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	
	audioProcessing();

	// Управление -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	
	// Мотор

	motor.setSpeed(_command.speed);

	// Команды кнопок

	bool _btnJoy = bitRead(_command.buttons, 0);	// Кнопка джойстика
	bool _btn1 = bitRead(_command.buttons, 1);		// Кнопка 1
	bool _btn2 = bitRead(_command.buttons, 2);		// Кнопка 2
	bool _btn3 = bitRead(_command.buttons, 3);		// Кнопка 3
	bool _btn4 = bitRead(_command.buttons, 4);		// Кнопка 4
	static bool btnJoyPrev = false,
				btn1Prev = false,
				btn2Prev = false,
				btn3Prev = false,
				btn4Prev = false;
	if (_btnJoy && !btnJoyPrev) {
		// Нажатие
		audioPlay(AudioTrack::obstacle);
		DEBUG_1_PRINTL("Нажата кнопка джойстика.");
	}
	if (_btn1 && !btn1Prev) {
		audioPlay(AudioTrack::test);
		DEBUG_1_PRINTL("Нажата кнопка 1.");
	}
	if (_btn2 && !btn2Prev) {
		audioStop();
		DEBUG_1_PRINTL("Нажата кнопка 2.");
	}
	if (_btn3 && !btn3Prev) {
		static bool on = false;
		on = !on;
		digitalWrite(LIGHT_PIN, on);
		DEBUG_1_PRINTL("Нажата кнопка 3.");
	}
	btnJoyPrev = _btnJoy;
	btn1Prev = _btn1;
	btn2Prev = _btn2;
	btn3Prev = _btn3;
	btn4Prev = _btn4;

	// Управление режимами RGB подсветки

	if (_linkOk) {
		// Есть связь
		AudioTrack _currentTrack = audioGetCurrentTrack();
		switch (_currentTrack) {
		case AudioTrack::none:
		case AudioTrack::linkOk:
			// Нормальная подсветка
			rgbSetMode(RgbMode::MEDUZA);
			break;
		case AudioTrack::obstacle:
		case AudioTrack::motorOverload:
			// Подсветка ошибки
			rgbSetMode(RgbMode::RED);
			break;
		case AudioTrack::test:
			// Все цвета
			rgbSetMode(RgbMode::ALL);
			break;
		default:
			break;
		}
	}
	else {
		// Нет связи
		// Подсветка ошибки
		rgbSetMode(RgbMode::RED);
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
			audioPlay(AudioTrack::obstacle);
			PRINTL("Выполнено.");
		}
		if (_cmd[0] == "reboot") {	
			// Перезагрузка
			rebootCmd = true;
			PRINTL("Выполнено.");
		}
		if (_cmd[0] == "rgb") {	
			// Подсветка
			if (_cmd[1] == "0") {	
				rgbOn = false;
				PRINTL("RGB выкл.");
			}
			else if (_cmd[1] == "1") {	
				rgbOn = true;
				PRINTL("RGB вкл.");
			}
			else if (_cmd[1] == "gamma") {
				PRINTL2("RGB gamma correction = ", rgbSwitchGammaCorrection());
			}
			else if (_cmd[1] == "breath") {
				PRINTL2("RGB breath = ", rgbSwitchBreath());
			}
		}
		if (_cmd[0] == "motor") {	
			// Управление мотором
			if (_cmd[1] == "brake") {	
			// Торможение
			motor.brake();
			PRINTL("Торможение.");
			}
			else {
				// Установка скорости (0 - выкл и свободное вращение)
				motor.setSpeed((int16_t)(_cmd[1]));
				PRINT("Задана скорость: ");
				PRINT_DATA((int16_t)(_cmd[1]));
				PRINTL(".");
			}
		}
		if (_cmd[0] == "light") {	
			// USB подсветка
			analogWrite(LIGHT_PIN,((int16_t)(_cmd[1])));
			PRINT("Подсветка: ");
			PRINT_DATA((int16_t)(_cmd[1]));
			PRINTL(".");
		}
	}

	// RGB лента ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	
	rgbProcessing();

	// Мотор ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
	
	motor.tick();	// Плавное изменение к указанной скорости с ускорением setAccel, вызывать в loop

	// Сброс вотчдог и намеренная перезагрузка ------------------------------------------------------------------------------------------------------------------------------------------------
	
	static TonTimer rebootTimer;
	rebootTimer.Parameters(!_linkOk,NO_LINK_REBOOT_TIMEOUT,TimeFormat::Seconds);
	static bool sendInfoMessage = false;
	if (!rebootTimer.Q() && !rebootCmd) {
		watchdog.reset();	// Сброс вотчдога выполняется только если не требуется перезагрузка из-за отсутствию связи или принудительно по команде
	}
	else if (!sendInfoMessage) {
		sendInfoMessage = true;
		audioPlay(AudioTrack::reboot);	// Голосовое информирование о перезагрузке
		PGM_P divider = PSTR("------------------------------------");
		Serial.println();
		FPRINTL(divider);
		Serial.println(F("ПЕРЕЗАГРУЗКА ПО КОМАНДЕ ИЛИ ОТСУТСТВИЮ СВЯЗИ"));
		FPRINTL(divider);
	}
}