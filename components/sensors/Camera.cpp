#include "Camera.hpp"
#include <cstdlib>

etl::optional<Camera> Camera::create(int buffsize,
                                     int queSize,
                                     const pc_uart_config_t &uartCfg,
                                     uart_port_t uartNum,
                                     int txPin,
                                     int rxPin,
                                     const EventGroup<EventGroupHandle_t> &eg)
{
    pc_uart_config_t cfg = uartCfg;
    if (cfg.baud_rate == 0)
    {
        cfg.parity = UART_PARITY_DISABLE;
        cfg.data_bits = UART_DATA_8_BITS;
        cfg.baud_rate = 115200;
        cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
        cfg.source_clk = UART_SCLK_DEFAULT;
        cfg.stop_bits = UART_STOP_BITS_1;
    }

    if (uart_param_config(uartNum, &cfg) != ESP_OK)
        return etl::nullopt;

    if (uart_set_pin(uartNum, txPin, rxPin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK)
        return etl::nullopt;

    QueueHandle_t rawQueue = nullptr;
    if (uart_driver_install(uartNum, buffsize, 0, queSize, &rawQueue, 0) != ESP_OK)
        return etl::nullopt;

    if (uart_enable_pattern_det_baud_intr(uartNum, '\n', 1, 9, 0, 0) != ESP_OK)
        return etl::nullopt;

    if (uart_pattern_queue_reset(uartNum, queSize) != ESP_OK)
        return etl::nullopt;

    return Camera{
        buffsize,
        queSize,
        cfg,
        uartNum,
        txPin,
        rxPin,
        EventQueue<QueueHandle_t>{rawQueue},
        eg
    };
}

uint32_t Camera::getSample() const
{
    return static_cast<uint32_t>(std::strtoul(last_word.c_str(), nullptr, 10));
}

bool Camera::stopListeningIT()
{
    return uart_disable_pattern_det_intr(uartNum) == ESP_OK;
}

bool Camera::listenIT()
{
    return uart_enable_pattern_det_baud_intr(uartNum, '\n', 1, 9, 0, 0) == ESP_OK;
}

bool Camera::turnOn()
{
    return uart_enable_pattern_det_baud_intr(uartNum, '\n', 1, 9, 0, 0) == ESP_OK;
}

bool Camera::turnOff()
{
    return uart_disable_pattern_det_intr(uartNum) == ESP_OK;
}
