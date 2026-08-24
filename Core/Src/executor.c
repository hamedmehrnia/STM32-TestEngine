#include "executor.h"
#include "main.h"
#include <string.h>

#define SPI_TIMEOUT_MS   100
#define I2C_TIMEOUT_MS   100

// pulls the CS line low, this tells the SPI chip "listen to me now"
static void spi_cs_select(void)
{
    HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_RESET);
}

// pulls the CS line high again, this tells the chip "stop listening"
static void spi_cs_deselect(void)
{
    HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);
}

// turns a letter like 'A' into the real GPIOA hardware pointer
static GPIO_TypeDef* decode_gpio_port(uint32_t encoded_pin)
{
    uint8_t port_letter = (uint8_t)(encoded_pin >> 8);
    switch (port_letter) {
        case 'A': return GPIOA;
        case 'B': return GPIOB;
        case 'C': return GPIOC;
        case 'D': return GPIOD;
        default:  return NULL;
    }
}

// turns a pin number like 5 into the bit mask the HAL library expects
static uint16_t decode_gpio_pin_mask(uint32_t encoded_pin)
{
    uint8_t pin_number = (uint8_t)(encoded_pin & 0xFF);
    return (uint16_t)(1U << pin_number);
}

void Executor_Init(void)
{
    spi_cs_deselect();
}

// runs exactly one command on the real hardware and fills in the result
void Executor_RunCommand(const ParsedCommand *cmd, ExecutorResult *result)
{
    memset(result, 0, sizeof(ExecutorResult));

    switch (cmd->type) {

        case CMD_DELAY:
            HAL_Delay(cmd->value);
            result->passed = true;
            break;

        case CMD_SPI_WRITE: {
            uint8_t tx_byte = (uint8_t)cmd->value;
            uint8_t rx_dummy;

            spi_cs_select();
            HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(
                &hspi1, &tx_byte, &rx_dummy, 1, SPI_TIMEOUT_MS);
            spi_cs_deselect();

            if (status != HAL_OK) {
                strcpy(result->message, "SPI_WRITE HAL error");
                result->passed = false;
            } else {
                result->passed = true;
            }
            break;
        }

        case CMD_SPI_READ: {
            uint8_t rx_buf[4] = {0};
            uint8_t tx_dummy = 0xFF;

            if (cmd->read_len > 4) {
                strcpy(result->message, "SPI_READ length too large (max 4)");
                result->passed = false;
                break;
            }

            spi_cs_select();
            HAL_StatusTypeDef status = HAL_OK;
            for (uint32_t i = 0; i < cmd->read_len && status == HAL_OK; i++) {
                status = HAL_SPI_TransmitReceive(
                    &hspi1, &tx_dummy, &rx_buf[i], 1, SPI_TIMEOUT_MS);
            }
            spi_cs_deselect();

            if (status != HAL_OK) {
                strcpy(result->message, "SPI_READ HAL error");
                result->passed = false;
                break;
            }

            uint32_t value = 0;
            for (uint32_t i = 0; i < cmd->read_len; i++) {
                value = (value << 8) | rx_buf[i];
            }
            result->actual_value = value;

            if (cmd->has_expect) {
                if (value == cmd->expect) {
                    result->passed = true;
                } else {
                    snprintf(result->message, sizeof(result->message),
                             "expected 0x%lX got 0x%lX",
                             (unsigned long)cmd->expect, (unsigned long)value);
                    result->passed = false;
                }
            } else {
                result->passed = true;
            }
            break;
        }

        case CMD_I2C_WRITE: {
            uint16_t dev_addr = (uint16_t)(cmd->arg1 << 1);
            uint8_t tx_byte = (uint8_t)cmd->value;

            HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(
                &hi2c1, dev_addr, &tx_byte, 1, I2C_TIMEOUT_MS);

            if (status != HAL_OK) {
                snprintf(result->message, sizeof(result->message),
                         "I2C_WRITE HAL error (0x%X)", status);
                result->passed = false;
            } else {
                result->passed = true;
            }
            break;
        }

        case CMD_I2C_READ: {
            uint16_t dev_addr = (uint16_t)(cmd->arg1 << 1);
            uint8_t rx_buf[4] = {0};

            if (cmd->read_len > 4) {
                strcpy(result->message, "I2C_READ length too large (max 4)");
                result->passed = false;
                break;
            }

            HAL_StatusTypeDef status = HAL_I2C_Master_Receive(
                &hi2c1, dev_addr, rx_buf, (uint16_t)cmd->read_len, I2C_TIMEOUT_MS);

            if (status != HAL_OK) {
                snprintf(result->message, sizeof(result->message),
                         "I2C_READ HAL error (0x%X)", status);
                result->passed = false;
                break;
            }

            uint32_t value = 0;
            for (uint32_t i = 0; i < cmd->read_len; i++) {
                value = (value << 8) | rx_buf[i];
            }
            result->actual_value = value;

            if (cmd->has_expect) {
                if (value == cmd->expect) {
                    result->passed = true;
                } else {
                    snprintf(result->message, sizeof(result->message),
                             "expected 0x%lX got 0x%lX",
                             (unsigned long)cmd->expect, (unsigned long)value);
                    result->passed = false;
                }
            } else {
                result->passed = true;
            }
            break;
        }

        case CMD_GPIO_READ: {
            GPIO_TypeDef *port = decode_gpio_port(cmd->arg1);
            uint16_t pin_mask = decode_gpio_pin_mask(cmd->arg1);

            if (port == NULL) {
                strcpy(result->message, "Invalid GPIO port");
                result->passed = false;
                break;
            }

            GPIO_PinState state = HAL_GPIO_ReadPin(port, pin_mask);
            result->actual_value = (state == GPIO_PIN_SET) ? 1 : 0;

            if (cmd->has_expect) {
                if (result->actual_value == cmd->expect) {
                    result->passed = true;
                } else {
                    snprintf(result->message, sizeof(result->message),
                             "expected %lu got %lu",
                             (unsigned long)cmd->expect, (unsigned long)result->actual_value);
                    result->passed = false;
                }
            } else {
                result->passed = true;
            }
            break;
        }

        case CMD_ADC_READ: {
            if (cmd->arg1 != 1) {
                strcpy(result->message, "Only ADC channel 1 is configured");
                result->passed = false;
                break;
            }

            HAL_ADC_Start(&hadc1);
            HAL_StatusTypeDef status = HAL_ADC_PollForConversion(&hadc1, 100);
            if (status != HAL_OK) {
                strcpy(result->message, "ADC conversion timeout");
                result->passed = false;
                HAL_ADC_Stop(&hadc1);
                break;
            }

            uint32_t raw_value = HAL_ADC_GetValue(&hadc1);
            HAL_ADC_Stop(&hadc1);

            float voltage = ((float)raw_value * 3.3f) / 4095.0f;
            result->actual_voltage = voltage;
            result->is_voltage = true;

            if (cmd->has_range) {
                if (voltage >= cmd->min_voltage && voltage <= cmd->max_voltage) {
                    result->passed = true;
                } else {
                    snprintf(result->message, sizeof(result->message),
                             "expected %.2fV-%.2fV got %.2fV",
                             cmd->min_voltage, cmd->max_voltage, voltage);
                    result->passed = false;
                }
            } else {
                result->passed = true;
            }
            break;
        }

        default:
            strcpy(result->message, "Unknown command type");
            result->passed = false;
            break;
    }
}
