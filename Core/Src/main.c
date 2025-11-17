/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * <h2><center>&copy; Copyright (c) 2023 STMicroelectronics.
 * All rights reserved.</center></h2>
 *
 * This software component is licensed by ST under BSD 3-Clause license,
 * the "License"; You may not use this file except in compliance with the
 * License. You may obtain a copy of the License at:
 *                        opensource.org/licenses/BSD-3-Clause
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "spi.h"
#include "tim.h"
#include "gpio.h"
#include "fsmc.h"
#include "button.h"
#include "uart.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "software_timer.h"
#include "lcd.h"
#include "ds3231.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MODE_VIEW_TIME     0
#define MODE_SET_TIME      1
#define MODE_SET_ALARM     2
#define MODE_UPDATE_UART   3

#define SET_HOUR    0
#define SET_MIN     1
#define SET_SEC     2
#define SET_DAY     3
#define SET_DATE    4
#define SET_MONTH   5
#define SET_YEAR    6
// UART Update States
#define UART_IDLE           0
#define UART_WAIT_HOURS     1
#define UART_WAIT_MINS      2
#define UART_WAIT_SECS      3
#define UART_WAIT_DAY       4
#define UART_WAIT_DATE      5
#define UART_WAIT_MONTH     6
#define UART_WAIT_YEAR      7
#define UART_COMPLETE       8
#define UART_ERROR			9
#define TIMEOUT_DURATION    200  // 10 giây (200 * 50ms)
#define MAX_RETRY           3
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint8_t system_mode = MODE_VIEW_TIME;
uint8_t set_parameter = SET_HOUR;
uint8_t alarm_parameter = SET_HOUR;

// Biến tạm để chỉnh giờ
uint8_t temp_hours = 0;
uint8_t temp_min = 0;
uint8_t temp_sec = 0;
uint8_t temp_day = 1;
uint8_t temp_date = 1;
uint8_t temp_month = 1;
uint8_t temp_year = 24;

// Biến hẹn giờ
uint8_t alarm_hours = 0;
uint8_t alarm_min = 0;
uint8_t alarm_sec = 0;
uint8_t alarm_enabled = 0;
uint8_t alarm_triggered = 0;

// Biến điều khiển
uint8_t blink_flag = 0;
uint8_t is_long_press = 0;
uint8_t blink_counter = 0;  // Đếm để tạo hiệu ứng chớp 2Hz

// UART Update variables
uint8_t uart_state = UART_IDLE;
uint8_t uart_buffer[10];
uint8_t uart_index = 0;
uint8_t uart_data_ready = 0;

// Biến tạm lưu dữ liệu UART
uint8_t uart_hours = 0;
uint8_t uart_min = 0;
uint8_t uart_sec = 0;
uint8_t uart_day = 1;
uint8_t uart_date = 1;
uint8_t uart_month = 1;
uint8_t uart_year = 24;

uint16_t timeout_counter = 0;
uint8_t retry_count = 0;
uint8_t error_displayed = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void init_system();
void fsm_mode_control(void);
void fsm_view_time(void);
void fsm_set_time(void);
void fsm_set_alarm(void);
void update_temp_time(void);
void save_time_to_rtc(void);
void check_alarm(void);
void display_alarm_effect(void);
void increment_parameter(uint8_t *param, uint8_t max_val, uint8_t min_val);
void updateTime(void);
void fsm_update_uart(void);  // Thêm FSM mới
void uart_process_data(void);  // Xử lý dữ liệu UART
uint8_t uart_parse_number(void);  // Parse chuỗi thành số

void uart_send_request(void);
uint8_t uart_validate_data(uint8_t value, uint8_t state);
void uart_handle_timeout(void);
void uart_display_error(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {
	/* USER CODE BEGIN 1 */

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* Configure the system clock */
	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	/* Initialize all configured peripherals */
	MX_GPIO_Init();
	MX_TIM2_Init();
	MX_SPI1_Init();
	MX_FSMC_Init();
	MX_I2C1_Init();
	MX_TIM4_Init();
	/* USER CODE BEGIN 2 */
	system_init();
	/* USER CODE END 2 */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	lcd_clear(BLACK);


	while (1) {
		while (!timer2_flag);
				timer2_flag = 0;

				button_scan();

				// Đếm để tạo hiệu ứng chớp 2Hz (250ms)
				blink_counter++;
				if (blink_counter >= 5) {  // 50ms * 5 = 250ms
					blink_counter = 0;
					blink_flag = !blink_flag;
				}

				if (system_mode == MODE_VIEW_TIME) {
					ds3231_read_time();
					check_alarm();
				}

				 if (system_mode == MODE_UPDATE_UART) {
				        if (uart_state != UART_IDLE &&
				            uart_state != UART_COMPLETE &&
				            uart_state != UART_ERROR) {
				            timeout_counter++;
				            if (timeout_counter >= TIMEOUT_DURATION) {
				                uart_handle_timeout();
				            }
				        }
				    }

				if (uart_data_ready) {
				        uart_process_data();
				        uart_data_ready = 0;
				    }

				fsm_mode_control();

				// Xử lý các FSM theo chế độ
				switch(system_mode) {
					case MODE_VIEW_TIME:
						fsm_view_time();
						break;
					case MODE_SET_TIME:
						fsm_set_time();
						break;
					case MODE_SET_ALARM:
						fsm_set_alarm();
						break;
					case MODE_UPDATE_UART:
					    fsm_update_uart();
					    break;
				}



		/* USER CODE END WHILE */

		/* USER CODE BEGIN 3 */
	}
	/* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

	/** Configure the main internal regulator output voltage
	 */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
	RCC_OscInitStruct.PLL.PLLM = 8;
	RCC_OscInitStruct.PLL.PLLN = 168;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
	RCC_OscInitStruct.PLL.PLLQ = 4;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV4;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) {
		Error_Handler();
	}
}

/* USER CODE BEGIN 4 */
/* ==================== HÀM KHỞI TẠO HỆ THỐNG ==================== */
void system_init(void) {
    HAL_GPIO_WritePin(OUTPUT_Y0_GPIO_Port, OUTPUT_Y0_Pin, 0);
    HAL_GPIO_WritePin(OUTPUT_Y1_GPIO_Port, OUTPUT_Y1_Pin, 0);
    HAL_GPIO_WritePin(DEBUG_LED_GPIO_Port, DEBUG_LED_Pin, 0);

    timer2_init();
    button_init();
    lcd_init();
    ds3231_init();
    uart_init_rs232();

    timer2_set(50);
}

/* ==================== FSM CHUYỂN ĐỔI CHẾ ĐỘ ==================== */
void fsm_mode_control(void) {
    // Nút MODE (button_count[0] == 1) để chuyển chế độ
    if (button_count[0] == 1) {
        system_mode = (system_mode + 1) % 4;
        lcd_clear(BLACK);

        if (system_mode == MODE_SET_TIME) {
            update_temp_time();
            set_parameter = SET_HOUR;
        } else if (system_mode == MODE_SET_ALARM) {
            alarm_parameter = SET_HOUR;
            alarm_triggered = 0;
        } else if (system_mode == MODE_UPDATE_UART) {
            // BÀI 3: Reset tất cả biến khi vào chế độ
            uart_state = UART_WAIT_HOURS;
            uart_index = 0;
            timeout_counter = 0;
            retry_count = 0;
            error_displayed = 0;
            uart_send_request();
        }
    }
}

/* ==================== FSM CHẾ ĐỘ XEM GIỜ ==================== */
void fsm_view_time(void) {
    lcd_show_string(10, 10, "CHE DO XEM GIO", WHITE, BLACK, 16, 0);

    lcd_show_string(10, 50, "Thu:", YELLOW, BLACK, 24, 0);
    lcd_show_int_num(80, 50, ds3231_day, 1, YELLOW, BLACK, 24);

    lcd_show_int_num(10, 80, ds3231_date, 2, CYAN, BLACK, 24);
    lcd_show_string(50, 80, "/", CYAN, BLACK, 24, 0);
    lcd_show_int_num(70, 80, ds3231_month, 2, CYAN, BLACK, 24);
    lcd_show_string(110, 80, "/", CYAN, BLACK, 24, 0);
    lcd_show_int_num(130, 80, ds3231_year, 2, CYAN, BLACK, 24);

    lcd_show_int_num(30, 120, ds3231_hours, 2, GREEN, BLACK, 32);
    lcd_show_string(90, 120, ":", GREEN, BLACK, 32, 0);
    lcd_show_int_num(110, 120, ds3231_min, 2, GREEN, BLACK, 32);
    lcd_show_string(170, 120, ":", GREEN, BLACK, 32, 0);
    lcd_show_int_num(190, 120, ds3231_sec, 2, GREEN, BLACK, 32);



    if (alarm_enabled) {
        lcd_show_string(10, 180, "Hen gio:", WHITE, BLACK, 16, 0);
        lcd_show_int_num(100, 180, alarm_hours, 2, YELLOW, BLACK, 16);
        lcd_show_string(130, 180, ":", YELLOW, BLACK, 16, 0);
        lcd_show_int_num(140, 180, alarm_min, 2, YELLOW, BLACK, 16);
        lcd_show_string(170, 180, ":", YELLOW, BLACK, 16, 0);
        lcd_show_int_num(180, 180, alarm_sec, 2, YELLOW, BLACK, 16);
    }

    if (alarm_triggered) {
        display_alarm_effect();
        if (button_count[1] == 1 || button_count[2] == 1) {
            alarm_triggered = 0;
            alarm_enabled = 0;
            lcd_clear(BLACK);
        }
    }
}

/* ==================== FSM CHẾ ĐỘ CHỈNH GIỜ ==================== */
void fsm_set_time(void) {
    lcd_show_string(10, 10, "CHE DO CHINH GIO", CYAN, BLACK, 16, 0);

    const char* param_names[] = {"GIO", "PHUT", "GIAY", "THU", "NGAY", "THANG", "NAM"};
    lcd_show_string(10, 40, "Chinh:", WHITE, BLACK, 16, 0);
    lcd_show_string(80, 40, (char*)param_names[set_parameter], YELLOW, BLACK, 16, 0);

    uint16_t color;

    color = (set_parameter == SET_HOUR && blink_flag) ? BLACK : GREEN;
    lcd_show_int_num(30, 80, temp_hours, 2, color, BLACK, 32);
    lcd_show_string(90, 80, ":", GREEN, BLACK, 32, 0);

    color = (set_parameter == SET_MIN && blink_flag) ? BLACK : GREEN;
    lcd_show_int_num(110, 80, temp_min, 2, color, BLACK, 32);
    lcd_show_string(170, 80, ":", GREEN, BLACK, 32, 0);

    color = (set_parameter == SET_SEC && blink_flag) ? BLACK : GREEN;
    lcd_show_int_num(190, 80, temp_sec, 2, color, BLACK, 32);

    color = (set_parameter == SET_DAY && blink_flag) ? BLACK : CYAN;
    lcd_show_int_num(10, 130, temp_day, 1, color, BLACK, 24);
    lcd_show_string(40, 130, "-", CYAN, BLACK, 24, 0);

    color = (set_parameter == SET_DATE && blink_flag) ? BLACK : CYAN;
    lcd_show_int_num(60, 130, temp_date, 2, color, BLACK, 24);
    lcd_show_string(100, 130, "/", CYAN, BLACK, 24, 0);

    color = (set_parameter == SET_MONTH && blink_flag) ? BLACK : CYAN;
    lcd_show_int_num(120, 130, temp_month, 2, color, BLACK, 24);
    lcd_show_string(160, 130, "/", CYAN, BLACK, 24, 0);

    color = (set_parameter == SET_YEAR && blink_flag) ? BLACK : CYAN;
    lcd_show_int_num(180, 130, temp_year, 2, color, BLACK, 24);

    lcd_show_string(10, 180, "UP: Tang", WHITE, BLACK, 16, 0);
    lcd_show_string(10, 200, "E: Luu & Tiep", WHITE, BLACK, 16, 0);

    // Nút tăng giá trị (button_count[1] == 1 - UP)
    if (button_count[3] == 1) {
        switch(set_parameter) {
            case SET_HOUR:  increment_parameter(&temp_hours, 23, 0); break;
            case SET_MIN:   increment_parameter(&temp_min, 59, 0); break;
            case SET_SEC:   increment_parameter(&temp_sec, 59, 0); break;
            case SET_DAY:   increment_parameter(&temp_day, 7, 1); break;
            case SET_DATE:  increment_parameter(&temp_date, 31, 1); break;
            case SET_MONTH: increment_parameter(&temp_month, 12, 1); break;
            case SET_YEAR:  increment_parameter(&temp_year, 99, 0); break;
        }
    }

    // Nhấn giữ nút UP (2 giây = 40 lần quét)
    if (button_count[3] == 40) {
        is_long_press = 1;
        timer4_set(200); // Tăng mỗi 200ms khi nhấn giữ
    }

    // Tăng liên tục khi nhấn giữ
    if (button_count[1] > 40 && button_count[1] % 4 == 0) {  // Mỗi 200ms (4*50ms)
        switch(set_parameter) {
            case SET_HOUR:  increment_parameter(&temp_hours, 23, 0); break;
            case SET_MIN:   increment_parameter(&temp_min, 59, 0); break;
            case SET_SEC:   increment_parameter(&temp_sec, 59, 0); break;
            case SET_DAY:   increment_parameter(&temp_day, 7, 1); break;
            case SET_DATE:  increment_parameter(&temp_date, 31, 1); break;
            case SET_MONTH: increment_parameter(&temp_month, 12, 1); break;
            case SET_YEAR:  increment_parameter(&temp_year, 99, 0); break;
        }
    }

    // Nút lưu và chuyển sang tham số tiếp theo (button_count[2] == 1 - E)
    if (button_count[12] == 1) {
        set_parameter++;
        if (set_parameter > SET_YEAR) {
            save_time_to_rtc();
            system_mode = MODE_VIEW_TIME;
            lcd_clear(BLACK);
        }
    }
}

/* ==================== FSM CHẾ ĐỘ HẸN GIỜ ==================== */
void fsm_set_alarm(void) {
    lcd_show_string(10, 10, "CHE DO HEN GIO", MAGENTA, BLACK, 16, 0);

    const char* param_names[] = {"GIO", "PHUT", "GIAY"};
    lcd_show_string(10, 40, "Chinh:", WHITE, BLACK, 16, 0);
    lcd_show_string(80, 40, (char*)param_names[alarm_parameter], YELLOW, BLACK, 16, 0);

    uint16_t color;

    color = (alarm_parameter == SET_HOUR && blink_flag) ? BLACK : MAGENTA;
    lcd_show_int_num(40, 90, alarm_hours, 2, color, BLACK, 32);
    lcd_show_string(100, 90, ":", MAGENTA, BLACK, 32, 0);

    color = (alarm_parameter == SET_MIN && blink_flag) ? BLACK : MAGENTA;
    lcd_show_int_num(120, 90, alarm_min, 2, color, BLACK, 32);
    lcd_show_string(180, 90, ":", MAGENTA, BLACK, 32, 0);

    color = (alarm_parameter == SET_SEC && blink_flag) ? BLACK : MAGENTA;
    lcd_show_int_num(200, 90, alarm_sec, 2, color, BLACK, 32);


    lcd_show_string(10, 150, "UP: Tang", WHITE, BLACK, 16, 0);
    lcd_show_string(10, 170, "E: Luu & Tiep", WHITE, BLACK, 16, 0);

    lcd_show_string(10, 210, "Trang thai:", WHITE, BLACK, 16, 0);
    if (alarm_enabled) {
        lcd_show_string(120, 210, "BAT", GREEN, BLACK, 16, 0);
    } else {
        lcd_show_string(120, 210, "TAT", RED, BLACK, 16, 0);
    }

    // Nút tăng giá trị (button_count[1] == 1 - UP)
    if (button_count[3] == 1) {
        switch(alarm_parameter) {
            case SET_HOUR: increment_parameter(&alarm_hours, 23, 0); break;
            case SET_MIN:  increment_parameter(&alarm_min, 59, 0); break;
            case SET_SEC:  increment_parameter(&alarm_sec, 59, 0); break;
        }
    }

    // Nhấn giữ nút UP
    if (button_count[3] == 40) {
        is_long_press = 1;
    }

    // Tăng liên tục khi nhấn giữ
    if (button_count[3] > 40 && button_count[3] % 4 == 0) {
        switch(alarm_parameter) {
            case SET_HOUR: increment_parameter(&alarm_hours, 23, 0); break;
            case SET_MIN:  increment_parameter(&alarm_min, 59, 0); break;
            case SET_SEC:  increment_parameter(&alarm_sec, 59, 0); break;
        }
    }

    // Nút lưu (button_count[2] == 1 - E)
    if (button_count[12] == 1) {
        alarm_parameter++;
        if (alarm_parameter > SET_SEC) {
            alarm_enabled = 1;
            alarm_triggered = 0;
            system_mode = MODE_VIEW_TIME;
            lcd_clear(BLACK);
        }
    }
}

/* ==================== FSM CHẾ ĐỘ CẬP NHẬT QUA UART - BÀI 3 ==================== */
void fsm_update_uart(void) {
    lcd_show_string(10, 10, "CHE DO CAP NHAT", BLUE, BLACK, 16, 0);
    lcd_show_string(10, 30, "QUA UART", BLUE, BLACK, 16, 0);

    // Hiển thị trạng thái
    if (uart_state == UART_ERROR) {
        uart_display_error();
        return;
    }

    // Hiển thị trạng thái đang chờ
    switch(uart_state) {
        case UART_WAIT_HOURS:
            lcd_show_string(10, 70, "Updating hours...   ", YELLOW, BLACK, 16, 0);
            break;
        case UART_WAIT_MINS:
            lcd_show_string(10, 70, "Updating minutes... ", YELLOW, BLACK, 16, 0);
            break;
        case UART_WAIT_SECS:
            lcd_show_string(10, 70, "Updating seconds... ", YELLOW, BLACK, 16, 0);
            break;
        case UART_WAIT_DAY:
            lcd_show_string(10, 70, "Updating day...     ", YELLOW, BLACK, 16, 0);
            break;
        case UART_WAIT_DATE:
            lcd_show_string(10, 70, "Updating date...    ", YELLOW, BLACK, 16, 0);
            break;
        case UART_WAIT_MONTH:
            lcd_show_string(10, 70, "Updating month...   ", YELLOW, BLACK, 16, 0);
            break;
        case UART_WAIT_YEAR:
            lcd_show_string(10, 70, "Updating year...    ", YELLOW, BLACK, 16, 0);
            break;
        case UART_COMPLETE:
            lcd_show_string(10, 70, "Complete!           ", GREEN, BLACK, 16, 0);
            break;
    }

    // BÀI 3: Hiển thị timeout và retry
    if (uart_state != UART_COMPLETE && uart_state != UART_IDLE) {
        lcd_show_string(10, 95, "Timeout:", WHITE, BLACK, 16, 0);
        lcd_show_int_num(90, 95, 10 - (timeout_counter / 20), 2, WHITE, BLACK, 16);
        lcd_show_string(120, 95, "s", WHITE, BLACK, 16, 0);

        lcd_show_string(10, 115, "Retry:", WHITE, BLACK, 16, 0);
        lcd_show_int_num(70, 115, retry_count, 1, WHITE, BLACK, 16);
        lcd_show_string(90, 115, "/3", WHITE, BLACK, 16, 0);
    }

    // Hiển thị dữ liệu đã nhận
    lcd_show_string(10, 140, "Received:", WHITE, BLACK, 16, 0);
    lcd_show_int_num(10, 160, uart_hours, 2, CYAN, BLACK, 24);
    lcd_show_string(50, 160, ":", CYAN, BLACK, 24, 0);
    lcd_show_int_num(70, 160, uart_min, 2, CYAN, BLACK, 24);
    lcd_show_string(110, 160, ":", CYAN, BLACK, 24, 0);
    lcd_show_int_num(130, 160, uart_sec, 2, CYAN, BLACK, 24);

    lcd_show_int_num(10, 190, uart_day, 1, YELLOW, BLACK, 24);
    lcd_show_string(40, 190, "-", YELLOW, BLACK, 24, 0);
    lcd_show_int_num(60, 190, uart_date, 2, YELLOW, BLACK, 24);
    lcd_show_string(100, 190, "/", YELLOW, BLACK, 24, 0);
    lcd_show_int_num(120, 190, uart_month, 2, YELLOW, BLACK, 24);
    lcd_show_string(160, 190, "/", YELLOW, BLACK, 24, 0);
    lcd_show_int_num(180, 190, uart_year, 2, YELLOW, BLACK, 24);
}

/* ==================== BÀI 3: GỬI REQUEST ==================== */
void uart_send_request(void) {
    timeout_counter = 0;  // Reset timeout
    uart_index = 0;       // Reset buffer

    switch(uart_state) {
        case UART_WAIT_HOURS:
            uart_rs232_send_string((uint8_t*)"Hours\n");
            break;
        case UART_WAIT_MINS:
            uart_rs232_send_string((uint8_t*)"Minutes\n");
            break;
        case UART_WAIT_SECS:
            uart_rs232_send_string((uint8_t*)"Seconds\n");
            break;
        case UART_WAIT_DAY:
            uart_rs232_send_string((uint8_t*)"Day\n");
            break;
        case UART_WAIT_DATE:
            uart_rs232_send_string((uint8_t*)"Date\n");
            break;
        case UART_WAIT_MONTH:
            uart_rs232_send_string((uint8_t*)"Month\n");
            break;
        case UART_WAIT_YEAR:
            uart_rs232_send_string((uint8_t*)"Year\n");
            break;
    }
}

/* ==================== BÀI 3: VALIDATE DỮ LIỆU ==================== */
uint8_t uart_validate_data(uint8_t value, uint8_t state) {
    switch(state) {
        case UART_WAIT_HOURS:
            return (value <= 23);
        case UART_WAIT_MINS:
        case UART_WAIT_SECS:
            return (value <= 59);
        case UART_WAIT_DAY:
            return (value >= 1 && value <= 7);
        case UART_WAIT_DATE:
            return (value >= 1 && value <= 31);
        case UART_WAIT_MONTH:
            return (value >= 1 && value <= 12);
        case UART_WAIT_YEAR:
            return (value <= 99);
        default:
            return 0;
    }
}

/* ==================== BÀI 3: XỬ LÝ TIMEOUT ==================== */
void uart_handle_timeout(void) {
    retry_count++;

    if (retry_count >= MAX_RETRY) {
        // Sau 3 lần gửi lại vẫn không nhận được
        uart_state = UART_ERROR;
        uart_rs232_send_string((uint8_t*)"ERROR: No response after 3 retries\n");
    } else {
        // Gửi lại request
        uart_send_request();

        char msg[50];
        sprintf(msg, "Retry %d: Resending request\n", retry_count);
        uart_rs232_send_string((uint8_t*)msg);
    }
}

/* ==================== BÀI 3: HIỂN THỊ LỖI ==================== */
void uart_display_error(void) {
    if (blink_flag) {
        lcd_show_string(10, 70, "!!! ERROR !!!", RED, BLACK, 24, 0);
    } else {
        lcd_show_string(10, 70, "             ", BLACK, BLACK, 24, 0);
    }

    lcd_show_string(10, 100, "No response from PC", WHITE, BLACK, 16, 0);
    lcd_show_string(10, 120, "after 3 retries", WHITE, BLACK, 16, 0);
    lcd_show_string(10, 150, "Press MODE to exit", YELLOW, BLACK, 16, 0);

    // Tự động quay về chế độ xem giờ sau 5 giây
    if (!error_displayed) {
        error_displayed = 1;
        // Có thể thêm timer để tự động quay về
    }
}

/* ==================== BÀI 3: XỬ LÝ DỮ LIỆU UART VỚI VALIDATION ==================== */
void uart_process_data(void) {
    uint8_t value = uart_parse_number();

    // BÀI 3: Validate dữ liệu
    if (!uart_validate_data(value, uart_state)) {
        // Dữ liệu không hợp lệ, gửi lại request
        char msg[50];
        sprintf(msg, "Invalid data: %d. Resending request\n", value);
        uart_rs232_send_string((uint8_t*)msg);

        uart_send_request();
        return;
    }

    // Reset retry count khi nhận được dữ liệu hợp lệ
    retry_count = 0;
    timeout_counter = 0;

    switch(uart_state) {
        case UART_WAIT_HOURS:
            uart_hours = value;
            uart_state = UART_WAIT_MINS;
            uart_send_request();
            break;

        case UART_WAIT_MINS:
            uart_min = value;
            uart_state = UART_WAIT_SECS;
            uart_send_request();
            break;

        case UART_WAIT_SECS:
            uart_sec = value;
            uart_state = UART_WAIT_DAY;
            uart_send_request();
            break;

        case UART_WAIT_DAY:
            uart_day = value;
            uart_state = UART_WAIT_DATE;
            uart_send_request();
            break;

        case UART_WAIT_DATE:
            uart_date = value;
            uart_state = UART_WAIT_MONTH;
            uart_send_request();
            break;

        case UART_WAIT_MONTH:
            uart_month = value;
            uart_state = UART_WAIT_YEAR;
            uart_send_request();
            break;

        case UART_WAIT_YEAR:
            uart_year = value;
            uart_state = UART_COMPLETE;

            // Lưu vào RTC
            ds3231_write(ADDRESS_YEAR, uart_year);
            ds3231_write(ADDRESS_MONTH, uart_month);
            ds3231_write(ADDRESS_DATE, uart_date);
            ds3231_write(ADDRESS_DAY, uart_day);
            ds3231_write(ADDRESS_HOUR, uart_hours);
            ds3231_write(ADDRESS_MIN, uart_min);
            ds3231_write(ADDRESS_SEC, uart_sec);

            uart_rs232_send_string((uint8_t*)"Update complete!\n");
            break;
    }

    uart_index = 0;
}

uint8_t uart_parse_number(void) {
    uint8_t result = 0;
    for(int i = 0; i < uart_index; i++) {
        if(uart_buffer[i] >= '0' && uart_buffer[i] <= '9') {
            result = result * 10 + (uart_buffer[i] - '0');
        }
    }
    return result;
}

/* ==================== HÀM PHỤ TRỢ ==================== */
void update_temp_time(void) {
    temp_hours = ds3231_hours;
    temp_min = ds3231_min;
    temp_sec = ds3231_sec;
    temp_day = ds3231_day;
    temp_date = ds3231_date;
    temp_month = ds3231_month;
    temp_year = ds3231_year;
}

void save_time_to_rtc(void) {
    ds3231_write(ADDRESS_YEAR, temp_year);
    ds3231_write(ADDRESS_MONTH, temp_month);
    ds3231_write(ADDRESS_DATE, temp_date);
    ds3231_write(ADDRESS_DAY, temp_day);
    ds3231_write(ADDRESS_HOUR, temp_hours);
    ds3231_write(ADDRESS_MIN, temp_min);
    ds3231_write(ADDRESS_SEC, temp_sec);
}

void check_alarm(void) {
    if (alarm_enabled && !alarm_triggered) {
        if (ds3231_hours == alarm_hours &&
            ds3231_min == alarm_min &&
            ds3231_sec == alarm_sec) {
            alarm_triggered = 1;
        }
    }
}

void display_alarm_effect(void) {
    static uint8_t effect_counter = 0;
    uint16_t colors[] = {RED, YELLOW, GREEN, CYAN, BLUE, MAGENTA};

    lcd_fill(0, 0, 240, 60, colors[effect_counter % 6]);
    lcd_show_string(40, 20, "!!! BAO DONG !!!", BLACK, colors[effect_counter % 6], 24, 0);

    effect_counter++;
    if (effect_counter >= 6) effect_counter = 0;
}

void increment_parameter(uint8_t *param, uint8_t max_val, uint8_t min_val) {
    (*param)++;
    if (*param > max_val) {
        *param = min_val;
    }
}

void updateTime(void) {
    ds3231_write(ADDRESS_YEAR, 24);
    ds3231_write(ADDRESS_MONTH, 11);
    ds3231_write(ADDRESS_DATE, 16);
    ds3231_write(ADDRESS_DAY, 7);
    ds3231_write(ADDRESS_HOUR, 15);
    ds3231_write(ADDRESS_MIN, 30);
    ds3231_write(ADDRESS_SEC, 0);
}


/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void) {
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1) {
	}
	/* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
