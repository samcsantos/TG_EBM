/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "usb_device.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "app_funcs.h"
#include "ad5933_stm32_2.h"
#include "usbd_cdc_if.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "math.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 64 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for ButtonTask */
osThreadId_t ButtonTaskHandle;
const osThreadAttr_t ButtonTask_attributes = {
  .name = "ButtonTask",
  .stack_size = 64 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for AppTask */
osThreadId_t AppTaskHandle;
const osThreadAttr_t AppTask_attributes = {
  .name = "AppTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for MeasureTask */
osThreadId_t MeasureTaskHandle;
const osThreadAttr_t MeasureTask_attributes = {
  .name = "MeasureTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for button_queue */
osMessageQueueId_t button_queueHandle;
const osMessageQueueAttr_t button_queue_attributes = {
  .name = "button_queue"
};
/* Definitions for usbRx_queue */
osMessageQueueId_t usbRx_queueHandle;
const osMessageQueueAttr_t usbRx_queue_attributes = {
  .name = "usbRx_queue"
};
/* Definitions for cmd_queue */
osMessageQueueId_t cmd_queueHandle;
const osMessageQueueAttr_t cmd_queue_attributes = {
  .name = "cmd_queue"
};
/* Definitions for ad5933_queue */
osMessageQueueId_t ad5933_queueHandle;
const osMessageQueueAttr_t ad5933_queue_attributes = {
  .name = "ad5933_queue"
};
/* USER CODE BEGIN PV */

/* Instância do AD5933 */
static AD5933_HandleTypeDef ad5933;

/* Dados de calibração */
static CalData_t cal_data;

/* Configuração atual */
static MeasCfg_t cur_cfg;

/* Estado da aplicação */
static AppState_t app_state;

/* Flag: após STOP, ir para CONFIG (long press) */
static uint8_t stop_to_config;


volatile uint32_t tnow = 0;
volatile uint8_t medindo = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
void StartDefaultTask(void *argument);
void fn_ButtonTask(void *argument);
void fn_AppTask(void *argument);
void fn_MeasureTask(void *argument);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
extern USBD_HandleTypeDef hUsbDeviceFS;
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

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
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of button_queue */
  button_queueHandle = osMessageQueueNew (2, sizeof(uint8_t), &button_queue_attributes);

  /* creation of usbRx_queue */
  usbRx_queueHandle = osMessageQueueNew (64, sizeof(uint8_t), &usbRx_queue_attributes);

  /* creation of cmd_queue */
  cmd_queueHandle = osMessageQueueNew (4, sizeof(Ad5933Cmd_t), &cmd_queue_attributes);

  /* creation of ad5933_queue */
  ad5933_queueHandle = osMessageQueueNew (8, sizeof(Ad5933Msg_t), &ad5933_queue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of ButtonTask */
  ButtonTaskHandle = osThreadNew(fn_ButtonTask, NULL, &ButtonTask_attributes);

  /* creation of AppTask */
  AppTaskHandle = osThreadNew(fn_AppTask, NULL, &AppTask_attributes);

  /* creation of MeasureTask */
  MeasureTaskHandle = osThreadNew(fn_MeasureTask, NULL, &MeasureTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */

  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USB;
  PeriphClkInit.UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : PB1 */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* init code for USB_DEVICE */
  MX_USB_DEVICE_Init();
  /* USER CODE BEGIN 5 */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_fn_ButtonTask */
/**
* @brief Function implementing the ButtonTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_fn_ButtonTask */
void fn_ButtonTask(void *argument)
{
  /* USER CODE BEGIN fn_ButtonTask */
	uint8_t last_raw = 1, stable = 1, pressed = 0, long_det = 0;
	uint8_t deb_cnt = 0;
	uint32_t press_tick = 0;

	/* Infinite loop */
	for (;;)
	{
		uint8_t raw = (uint8_t)HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1);

		if (raw != last_raw)
		{
			last_raw = raw;
			deb_cnt = 0;
		}
		else
		{
			if (deb_cnt < 255U) deb_cnt++;
		}

		if (deb_cnt >= (BTN_DEBOUNCE_MS / BTN_POLL_MS))
		{
			if (raw != stable)
			{
				stable = raw;
				if (stable == 0U)
				{
					pressed = 1;
					long_det = 0;
					press_tick = HAL_GetTick();
				}
				else
				{
					if (pressed && !long_det)
					{
						uint8_t ev = BTN_EV_SHORT;
						osMessageQueuePut(button_queueHandle, &ev, 0, 0);
					}
					pressed = 0;
					long_det = 0;
				}
			}
		}

		if (pressed && stable == 0U && !long_det)
		{
			if ((HAL_GetTick() - press_tick) >= BTN_LONG_PRESS_MS)
			{
				long_det = 1;
				uint8_t ev = BTN_EV_LONG;
				osMessageQueuePut(button_queueHandle, &ev, 0, 0);
			}
		}

		osDelay(BTN_POLL_MS);
	}

  /* USER CODE END fn_ButtonTask */
}

/* USER CODE BEGIN Header_fn_AppTask */
/**
* @brief Function implementing the AppTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_fn_AppTask */
void fn_AppTask(void *argument)
{
  /* USER CODE BEGIN fn_AppTask */
	char line[32];
	uint8_t line_len = 0;


	cur_cfg.freq_hz  = 50000U;
	cur_cfg.rcal_ohm = 1000U;
	cur_cfg.range    = AD5933_RANGE_1000mVpp;
	cur_cfg.gain     = AD5933_GAIN_X1;
	memset(&cal_data, 0, sizeof(cal_data));
	app_state = ST_CONFIG;
	stop_to_config = 0;

	/* Wait USB */
	uint32_t t0 = HAL_GetTick();
	while (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED)
	{
		osDelay(5);
		if ((HAL_GetTick() - t0) > 3000U) break;
	}
	osDelay(100);

	print_banner();
	print_help();
	print_cfg(&cur_cfg);
	usb_puts("STATE: CONFIG\r\n");
  /* Infinite loop */
  for(;;)
  {
	  /* USB RX */
	  uint8_t b;
	  while (osMessageQueueGet(usbRx_queueHandle, &b, NULL, 0) == osOK)
	  {
		  if (app_state != ST_CONFIG) continue;
		  if (b == '\r' || b == '\n')
		  {
			  if (line_len > 0)
			  {
				  line[line_len] = '\0';
				  uint8_t inv = 0;
				  parse_cmd(line, &cur_cfg, &inv);
				  if (inv) cal_data.valid = 0;
				  line_len = 0;
			  }
		  }
		  else if (line_len < 31U)
		  {
			  line[line_len++] = (char)b;
		  }
	  }

	  /* Button */
	  uint8_t bev;
	  if (osMessageQueueGet(button_queueHandle, &bev, NULL, 0) == osOK)
	  {
		  if (app_state == ST_CONFIG)
		  {
			  if (bev == BTN_EV_SHORT)
			  {
				  usb_puts("Calibrating...\r\n");
				  Ad5933Cmd_t c = {CMD_CAL, cur_cfg};
				  osStatus_t ret = osMessageQueuePut(cmd_queueHandle, &c, 0, 100);
				  if (ret != osOK)
				  {
					  usb_puts("[ERR] Put CMD_CAL falhou: ");
					  usb_u32((uint32_t)ret);
					  usb_puts("\r\n");
					  app_state = ST_ERROR;
				  }
				  else
				  {
					  app_state = ST_CALIBRATING;
				  }
			  }
			  else if (bev == BTN_EV_LONG)
			  {
				  cur_cfg.freq_hz  = 50000U;
				  cur_cfg.rcal_ohm = 1000U;
				  cur_cfg.range    = AD5933_RANGE_1000mVpp;
				  cur_cfg.gain     = AD5933_GAIN_X1;
				  cal_data.valid = 0;
				  usb_puts("Defaults restored.\r\n");
			  }
		  }
		  else if (app_state == ST_READY)
		  {
			  if (bev == BTN_EV_SHORT)
			  {
				  usb_puts("# real,imag,v,i,mag,phase\r\n");
				  Ad5933Cmd_t c = {CMD_START, cur_cfg};
				  osMessageQueuePut(cmd_queueHandle, &c, 0, 100);
				  app_state = ST_MEASURING;
			  }
			  else if (bev == BTN_EV_LONG)
			  {
				  cal_data.valid = 0;
				  app_state = ST_CONFIG;
				  usb_puts("STATE: CONFIG. Cal invalid.\r\n");
			  }
		  }
		  else if (app_state == ST_MEASURING)
		  {
			  Ad5933Cmd_t c;
			  c.cmd = CMD_STOP;
			  memset(&c.cfg, 0, sizeof(c.cfg));
			  osMessageQueuePut(cmd_queueHandle, &c, 0, 100);
			  app_state = ST_STOPPING;
			  stop_to_config = (bev == BTN_EV_LONG) ? 1 : 0;
		  }
		  else if (app_state == ST_ERROR)
		  {
			  if (bev == BTN_EV_SHORT)
			  {
				  if (cal_data.valid)
				  {
					  app_state = ST_READY;
					  usb_puts("STATE: READY\r\n");
				  }
				  else
				  {
					  usb_puts("Calibrating...\r\n");
					  Ad5933Cmd_t c = {CMD_CAL, cur_cfg};
					  osMessageQueuePut(cmd_queueHandle, &c, 0, 100);
					  app_state = ST_CALIBRATING;

				  }
			  }
			  else
			  {
				  cal_data.valid = 0;
				  app_state = ST_CONFIG;
				  usb_puts("STATE: CONFIG\r\n");
			  }
		  }
	  }

	  /* AD5933 messages */
	  Ad5933Msg_t msg;
	  while (osMessageQueueGet(ad5933_queueHandle, &msg, NULL, 0) == osOK)
	  {
		  switch (msg.type)
		  {
			  case MSG_HW_OK:
				  usb_puts("AD5933 OK\r\n");
				  break;
			  case MSG_HW_ERR:
				  usb_puts("ERR: HW init\r\n");
				  app_state = ST_ERROR;
				  break;
			  case MSG_CAL_OK:
				  cal_data.valid = 1;
				  app_state = ST_READY;
				  usb_puts("Cal OK. STATE: READY\r\n");
				  break;
			  case MSG_CAL_ERR:
				  cal_data.valid = 0;
				  app_state = ST_ERROR;
				  usb_puts("ERR: Cal fail\r\n");
				  break;
			  case MSG_SAMPLE:
				  if (app_state == ST_MEASURING)
					  print_csv(&msg.smp);
				  break;
			  case MSG_STOPPED:
				  if (app_state == ST_STOPPING)
				  {
					  if (stop_to_config)
					  {
						  cal_data.valid = 0;
						  app_state = ST_CONFIG;
						  usb_puts("STATE: CONFIG\r\n");
					  }
					  else
					  {
						  app_state = ST_READY;
						  usb_puts("Stopped. STATE: READY\r\n");
					  }
					  stop_to_config = 0;
				  }
				  break;
			  case MSG_ERR:
				  app_state = ST_ERROR;
				  usb_puts("ERR: meas\r\n");
				  break;
		  }
	  }

	  osDelay(5);
	  } // End for infinite loop
  /* USER CODE END fn_AppTask */
}

/* USER CODE BEGIN Header_fn_MeasureTask */
/**
* @brief Function implementing the MeasureTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_fn_MeasureTask */
void fn_MeasureTask(void *argument)
{
  /* USER CODE BEGIN fn_MeasureTask */

    /* Todas as variáveis grandes são static para não usar stack */
    static Ad5933Msg_t msg;
    static Ad5933Cmd_t cmd;
    static HAL_StatusTypeDef st;
    static int16_t re, im;
    static uint8_t ready;
    static uint32_t t0;

    memset(&cal_data, 0, sizeof(cal_data));
    AD5933_Init(&ad5933, &hi2c1);

    st = HAL_I2C_IsDeviceReady(&hi2c1, AD5933_I2C_ADDR, 3, 100);
    memset(&msg, 0, sizeof(msg));

    if (st != HAL_OK)
    {
        msg.type = MSG_HW_ERR;
        msg.err = (uint32_t)st;
        osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
        for (;;) osDelay(1000);
    }



    AD5933_Reset(&ad5933);
    osDelay(20);
    AD5933_SetSystemClock(&ad5933, AD5933_CONTROL_INT_SYSCLK, 0);

    msg.type = MSG_HW_OK;
    osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);

    for (;;)
    {
        if (osMessageQueueGet(cmd_queueHandle, &cmd, NULL, osWaitForever) != osOK)
            continue;

        if (cmd.cmd == CMD_CAL)
        {
            AD5933_SetRangeAndGain(&ad5933, cmd.cfg.range, cmd.cfg.gain);
            AD5933_SetSettlingTime(&ad5933, AD5933_SETTLING_X1, AD5933_SETTLING_CYCLES);
            AD5933_ConfigSweep(&ad5933, cmd.cfg.freq_hz, 0, 0);
            AD5933_StartSweep(&ad5933);

            ready = 0;
            t0 = HAL_GetTick();
            while (!ready)
            {
                AD5933_IsDataReady(&ad5933, &ready);
                if ((HAL_GetTick() - t0) > AD5933_DATA_TIMEOUT_MS) break;
                if (!ready) osDelay(2);
            }

            st = AD5933_GetData(&ad5933, &re, &im);

            memset(&msg, 0, sizeof(msg));
            if (st != HAL_OK || !ready)
            {
                msg.type = MSG_CAL_ERR;
                msg.err = 1;
            }
            else
            {
                float mag = sqrtf((float)re * (float)re + (float)im * (float)im);
                if (mag < 10.0f)
                {
                    msg.type = MSG_CAL_ERR;
                    msg.err = 2;
                }
                else
                {
                    cal_data.valid = 1;
                    cal_data.real  = re;
                    cal_data.imag  = im;
                    cal_data.rcal  = cmd.cfg.rcal_ohm;
                    cal_data.freq  = cmd.cfg.freq_hz;
                    cal_data.range = cmd.cfg.range;
                    cal_data.gain  = cmd.cfg.gain;
                    msg.type = MSG_CAL_OK;
                }
            }
            osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
        }
        else if (cmd.cmd == CMD_START)
        {
            memset(&msg, 0, sizeof(msg));
            if (!cal_data.valid ||
                cal_data.freq  != cmd.cfg.freq_hz ||
                cal_data.range != cmd.cfg.range   ||
                cal_data.gain  != cmd.cfg.gain    ||
                cal_data.rcal  != cmd.cfg.rcal_ohm)
            {
                msg.type = MSG_ERR;
                msg.err = 10;
                osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
                continue;
            }

            AD5933_SetRangeAndGain(&ad5933, cmd.cfg.range, cmd.cfg.gain);
            AD5933_SetSettlingTime(&ad5933, AD5933_SETTLING_X1, AD5933_SETTLING_CYCLES);
            AD5933_ConfigSweep(&ad5933, cmd.cfg.freq_hz, 0, 0);

            float vrms = range_vrms(cmd.cfg.range);
            float rout = range_rout(cmd.cfg.range);

            for (;;)
            {

            	Ad5933Cmd_t sc;
                if (osMessageQueueGet(cmd_queueHandle, &sc, NULL, 0) == osOK)
                {
                    if (sc.cmd == CMD_STOP)
                    {
                        memset(&msg, 0, sizeof(msg));
                        msg.type = MSG_STOPPED;
                        osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
                        break;
                    }
                }

                AD5933_StartSweep(&ad5933);

                ready = 0;
                t0 = HAL_GetTick();
                while (!ready)
                {
                    Ad5933Cmd_t sc2;
                    if (osMessageQueueGet(cmd_queueHandle, &sc2, NULL, 0) == osOK)
                    {
                        if (sc2.cmd == CMD_STOP)
                        {
                            memset(&msg, 0, sizeof(msg));
                            msg.type = MSG_STOPPED;
                            osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
                            goto meas_done;
                        }
                    }
                    AD5933_IsDataReady(&ad5933, &ready);
                    if ((HAL_GetTick() - t0) > AD5933_DATA_TIMEOUT_MS) break;
                    if (!ready) osDelay(2);
                }

                st = AD5933_GetData(&ad5933, &re, &im);

                if (st != HAL_OK || !ready)
                {
                    memset(&msg, 0, sizeof(msg));
                    msg.type = MSG_ERR;
                    msg.err = 20;
                    osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
                    break;
                }

                calc_impedance(cal_data.real, cal_data.imag,
                               re, im, cmd.cfg.rcal_ohm, rout, &msg.smp);

                float zr  = msg.smp.z_real + rout;
                float zt  = sqrtf(zr * zr + msg.smp.z_imag * msg.smp.z_imag);
                float i_a = (zt > 0.01f) ? (vrms * AD5933_EXT_ATTEN / zt) : 0.0f;  /* A rms */
                msg.smp.i_ma  = i_a * 1000.0f;
                msg.smp.v_rms = i_a * msg.smp.z_mag;      /* tensao no DUT, V rms */

//                msg.smp.v_rms = vrms;
//                if (msg.smp.z_mag > 1.0f)
//                    msg.smp.i_ma = (vrms / msg.smp.z_mag) * 1000.0f;
//                else
//                    msg.smp.i_ma = 0.0f;

                msg.type = MSG_SAMPLE;
                msg.err = 0;
                osMessageQueuePut(ad5933_queueHandle, &msg, 0, 0);
                osDelay(AD5933_SAMPLE_GAP_MS);
            }
            meas_done:;
        }
    }
  /* USER CODE END fn_MeasureTask */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM4 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM4)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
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
