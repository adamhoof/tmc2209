#include "tmc2209.h"
#include <string.h>
#include "esp_log.h"
#include "esp_rom_sys.h"
#include <math.h>

static const char* TAG = "TMC2209";

#define TMC_SYNC 0x05
#define READ_FLAG 0x00
#define WRITE_FLAG 0x80
#define UART_TIMEOUT_MS 50

TMC2209::TMC2209(uart_port_t uart_num, gpio_num_t tx_pin, gpio_num_t rx_pin, uint8_t addr)
    : _uart_num(uart_num), _tx_pin(tx_pin), _rx_pin(rx_pin), _addr(addr) {
    defaults();
}

esp_err_t TMC2209::begin(int baud_rate) {
    uart_config_t uart_config = {
        .baud_rate = baud_rate,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(_uart_num, 256, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(_uart_num, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(_uart_num, _tx_pin, _rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    // Initialize chip from defaults
    pdn_disable(true);
    mstep_reg_select(true);
    return ESP_OK;
}

void TMC2209::defaults() {
    GCONF_register.i_scale_analog = 1;
    GCONF_register.internal_rsense = 0;
    GCONF_register.en_spreadcycle = 0;
    GCONF_register.multistep_filt = 1;
    IHOLD_IRUN_register.iholddelay = 1;
    TPOWERDOWN_register.sr = 20;
    CHOPCONF_register.sr = 0x10000053;
    PWMCONF_register.sr = 0xC10D0024;
}

void TMC2209::push() {
    GCONF(GCONF_register.sr);
    IHOLD_IRUN(IHOLD_IRUN_register.sr);
    SLAVECONF(SLAVECONF_register.sr);
    TPOWERDOWN(TPOWERDOWN_register.sr);
    TPWMTHRS(TPWMTHRS_register.sr);
    VACTUAL(VACTUAL_register.sr);
    CHOPCONF(CHOPCONF_register.sr);
    PWMCONF(PWMCONF_register.sr);
    TCOOLTHRS(TCOOLTHRS_register.sr);
    SGTHRS(SGTHRS_register.sr);
    COOLCONF(COOLCONF_register.sr);
}

bool TMC2209::test_connection() {
    uint8_t ver = version();
    if (ver == 0x21) {
        ESP_LOGI(TAG, "TMC2209 connection OK (version 0x%02X)", ver);
        return true;
    }
    ESP_LOGE(TAG, "TMC2209 connection FAILED (version 0x%02X, expected 0x21)", ver);
    return false;
}

void TMC2209::write(uint8_t reg, uint32_t data) {
    uint8_t datagram[8];
    datagram[0] = TMC_SYNC;
    datagram[1] = _addr;
    datagram[2] = reg | WRITE_FLAG;
    datagram[3] = (data >> 24) & 0xFF;
    datagram[4] = (data >> 16) & 0xFF;
    datagram[5] = (data >> 8) & 0xFF;
    datagram[6] = data & 0xFF;
    datagram[7] = calcCRC(datagram, 7);

    uart_write_bytes(_uart_num, (const char*)datagram, 8);
    // Minimal delay to allow chip to process
    esp_rom_delay_us(500);
    // Flush echo bytes from single-wire UART setup
    uart_flush_input(_uart_num);
}

uint32_t TMC2209::read(uint8_t reg) {
    uint8_t txDatagram[4];
    txDatagram[0] = TMC_SYNC;
    txDatagram[1] = _addr;
    txDatagram[2] = reg;
    txDatagram[3] = calcCRC(txDatagram, 3);

    for (int attempt = 0; attempt < 3; attempt++) {
        uart_flush_input(_uart_num);
        uart_write_bytes(_uart_num, (const char*)txDatagram, 4);

        uint8_t rxBuffer[32];
        int len = uart_read_bytes(_uart_num, rxBuffer, 32, pdMS_TO_TICKS(UART_TIMEOUT_MS));

        if (len >= 8) {
            for (int i = 0; i <= len - 8; i++) {
                if (rxBuffer[i] == 0x05 && rxBuffer[i+1] == 0xFF && rxBuffer[i+2] == reg) {
                    uint8_t calculatedCRC = calcCRC(&rxBuffer[i], 7);
                    uint8_t receivedCRC = rxBuffer[i+7];

                    if (calculatedCRC == receivedCRC) {
                        return ((uint32_t)rxBuffer[i+3] << 24) | ((uint32_t)rxBuffer[i+4] << 16) | ((uint32_t)rxBuffer[i+5] << 8) | rxBuffer[i+6];
                    }
                    ESP_LOGW(TAG, "CRC Mismatch on attempt %d", attempt);
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    ESP_LOGE(TAG, "Read Failed after 3 attempts for reg 0x%02x", reg);
    return 0;
}

uint8_t TMC2209::calcCRC(uint8_t* datagram, uint8_t len) {
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++) {
        uint8_t currentByte = datagram[i];
        for (uint8_t j = 0; j < 8; j++) {
            if ((crc >> 7) ^ (currentByte & 0x01)) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc = (crc << 1);
            }
            currentByte = currentByte >> 1;
        }
    }
    return crc;
}

bool TMC2209::isEnabled() { return !enn() && toff(); }

// --- GCONF ---
void TMC2209::GCONF(uint32_t input) { GCONF_register.sr = input; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
uint32_t TMC2209::GCONF() { return read(TMC2209_n::GCONF_t::address); }
void TMC2209::I_scale_analog(bool B) { GCONF_register.i_scale_analog = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::internal_Rsense(bool B) { GCONF_register.internal_rsense = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::en_spreadCycle(bool B) { GCONF_register.en_spreadcycle = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::shaft(bool B) { GCONF_register.shaft = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::index_otpw(bool B) { GCONF_register.index_otpw = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::index_step(bool B) { GCONF_register.index_step = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::pdn_disable(bool B) { GCONF_register.pdn_disable = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::mstep_reg_select(bool B) { GCONF_register.mstep_reg_select = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }
void TMC2209::multistep_filt(bool B) { GCONF_register.multistep_filt = B; write(TMC2209_n::GCONF_t::address, GCONF_register.sr); }

bool TMC2209::I_scale_analog() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.i_scale_analog; }
bool TMC2209::internal_Rsense() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.internal_rsense; }
bool TMC2209::en_spreadCycle() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.en_spreadcycle; }
bool TMC2209::shaft() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.shaft; }
bool TMC2209::index_otpw() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.index_otpw; }
bool TMC2209::index_step() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.index_step; }
bool TMC2209::pdn_disable() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.pdn_disable; }
bool TMC2209::mstep_reg_select() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.mstep_reg_select; }
bool TMC2209::multistep_filt() { TMC2209_n::GCONF_t r{0}; r.sr = GCONF(); return r.multistep_filt; }

// --- GSTAT ---
void TMC2209::GSTAT(uint8_t input) { write(TMC2209_n::GSTAT_t::address, input); } // RC, Write 1 to clear
uint8_t TMC2209::GSTAT() { return read(TMC2209_n::GSTAT_t::address); }
bool TMC2209::reset() { TMC2209_n::GSTAT_t r{0}; r.sr = GSTAT(); return r.reset; }
bool TMC2209::drv_err() { TMC2209_n::GSTAT_t r{0}; r.sr = GSTAT(); return r.drv_err; }
bool TMC2209::uv_cp() { TMC2209_n::GSTAT_t r{0}; r.sr = GSTAT(); return r.uv_cp; }

// --- IFCNT ---
uint8_t TMC2209::IFCNT() { return read(TMC2209_n::IFCNT_t::address); }

// --- SLAVECONF ---
void TMC2209::SLAVECONF(uint16_t input) { SLAVECONF_register.sr = input; write(TMC2209_n::SLAVECONF_t::address, SLAVECONF_register.sr); }
uint16_t TMC2209::SLAVECONF() { return SLAVECONF_register.sr; }
void TMC2209::senddelay(uint8_t B) { SLAVECONF_register.senddelay = B; write(TMC2209_n::SLAVECONF_t::address, SLAVECONF_register.sr); }
uint8_t TMC2209::senddelay() { return SLAVECONF_register.senddelay; }

// --- IOIN ---
uint32_t TMC2209::IOIN() { return read(TMC2209_n::IOIN_t::address); }
bool TMC2209::enn() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.enn; }
bool TMC2209::ms1() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.ms1; }
bool TMC2209::ms2() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.ms2; }
bool TMC2209::diag() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.diag; }
bool TMC2209::pdn_uart() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.pdn_uart; }
bool TMC2209::step() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.step; }
bool TMC2209::spread_en() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.spread_en; }
bool TMC2209::dir() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.dir; }
uint8_t TMC2209::version() { TMC2209_n::IOIN_t r{0}; r.sr = IOIN(); return r.version; }

// --- IHOLD_IRUN ---
void TMC2209::IHOLD_IRUN(uint32_t input) { IHOLD_IRUN_register.sr = input; write(TMC2209_n::IHOLD_IRUN_t::address, IHOLD_IRUN_register.sr); }
uint32_t TMC2209::IHOLD_IRUN() { return IHOLD_IRUN_register.sr; }
void TMC2209::ihold(uint8_t B) { IHOLD_IRUN_register.ihold = B; write(TMC2209_n::IHOLD_IRUN_t::address, IHOLD_IRUN_register.sr); }
void TMC2209::irun(uint8_t B) { IHOLD_IRUN_register.irun = B; write(TMC2209_n::IHOLD_IRUN_t::address, IHOLD_IRUN_register.sr); }
void TMC2209::iholddelay(uint8_t B) { IHOLD_IRUN_register.iholddelay = B; write(TMC2209_n::IHOLD_IRUN_t::address, IHOLD_IRUN_register.sr); }
uint8_t TMC2209::ihold() { return IHOLD_IRUN_register.ihold; }
uint8_t TMC2209::irun() { return IHOLD_IRUN_register.irun; }
uint8_t TMC2209::iholddelay() { return IHOLD_IRUN_register.iholddelay; }

// --- TPOWERDOWN ---
void TMC2209::TPOWERDOWN(uint8_t input) { TPOWERDOWN_register.sr = input; write(TMC2209_n::TPOWERDOWN_t::address, TPOWERDOWN_register.sr); }
uint8_t TMC2209::TPOWERDOWN() { return TPOWERDOWN_register.sr; }

// --- TSTEP ---
uint32_t TMC2209::TSTEP() { return read(TMC2209_n::TSTEP_t::address); }

// --- TPWMTHRS ---
void TMC2209::TPWMTHRS(uint32_t input) { TPWMTHRS_register.sr = input; write(TMC2209_n::TPWMTHRS_t::address, TPWMTHRS_register.sr); }
uint32_t TMC2209::TPWMTHRS() { return TPWMTHRS_register.sr; }

// --- TCOOLTHRS ---
void TMC2209::TCOOLTHRS(uint32_t input) { TCOOLTHRS_register.sr = input; write(TMC2209_n::TCOOLTHRS_t::address, TCOOLTHRS_register.sr); }
uint32_t TMC2209::TCOOLTHRS() { return TCOOLTHRS_register.sr; }

// --- VACTUAL ---
void TMC2209::VACTUAL(uint32_t input) { VACTUAL_register.sr = input; write(TMC2209_n::VACTUAL_t::address, VACTUAL_register.sr); }
uint32_t TMC2209::VACTUAL() { return VACTUAL_register.sr; }

// --- SGTHRS ---
void TMC2209::SGTHRS(uint8_t input) { SGTHRS_register.sr = input; write(TMC2209_n::SGTHRS_t::address, SGTHRS_register.sr); }
uint8_t TMC2209::SGTHRS() { return SGTHRS_register.sr; }

// --- SG_RESULT ---
uint16_t TMC2209::SG_RESULT() { return read(TMC2209_n::SG_RESULT_t::address); }

// --- COOLCONF ---
void TMC2209::COOLCONF(uint16_t input) { COOLCONF_register.sr = input; write(TMC2209_n::COOLCONF_t::address, COOLCONF_register.sr); }
uint16_t TMC2209::COOLCONF() { return COOLCONF_register.sr; }
void TMC2209::semin(uint8_t B) { COOLCONF_register.semin = B; write(TMC2209_n::COOLCONF_t::address, COOLCONF_register.sr); }
void TMC2209::seup(uint8_t B) { COOLCONF_register.seup = B; write(TMC2209_n::COOLCONF_t::address, COOLCONF_register.sr); }
void TMC2209::semax(uint8_t B) { COOLCONF_register.semax = B; write(TMC2209_n::COOLCONF_t::address, COOLCONF_register.sr); }
void TMC2209::sedn(uint8_t B) { COOLCONF_register.sedn = B; write(TMC2209_n::COOLCONF_t::address, COOLCONF_register.sr); }
void TMC2209::seimin(bool B) { COOLCONF_register.seimin = B; write(TMC2209_n::COOLCONF_t::address, COOLCONF_register.sr); }
uint8_t TMC2209::semin() { return COOLCONF_register.semin; }
uint8_t TMC2209::seup() { return COOLCONF_register.seup; }
uint8_t TMC2209::semax() { return COOLCONF_register.semax; }
uint8_t TMC2209::sedn() { return COOLCONF_register.sedn; }
bool TMC2209::seimin() { return COOLCONF_register.seimin; }

// --- MSCNT ---
uint16_t TMC2209::MSCNT() { return read(TMC2209_n::MSCNT_t::address); }

// --- MSCURACT ---
uint32_t TMC2209::MSCURACT() { return read(TMC2209_n::MSCURACT_t::address); }
int16_t TMC2209::cur_a() {
    TMC2209_n::MSCURACT_t r{0}; r.sr = MSCURACT();
    int16_t value = r.cur_a;
    if (value > 255) value -= 512;
    return value;
}
int16_t TMC2209::cur_b() {
    TMC2209_n::MSCURACT_t r{0}; r.sr = MSCURACT();
    int16_t value = r.cur_b;
    if (value > 255) value -= 512;
    return value;
}

// --- CHOPCONF ---
void TMC2209::CHOPCONF(uint32_t input) { CHOPCONF_register.sr = input; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
uint32_t TMC2209::CHOPCONF() { return read(TMC2209_n::CHOPCONF_t::address); }
void TMC2209::toff(uint8_t B) { CHOPCONF_register.toff = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::hstrt(uint8_t B) { CHOPCONF_register.hstrt = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::hend(uint8_t B) { CHOPCONF_register.hend = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::tbl(uint8_t B) { CHOPCONF_register.tbl = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::vsense(bool B) { CHOPCONF_register.vsense = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::mres(uint8_t B) { CHOPCONF_register.mres = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::intpol(bool B) { CHOPCONF_register.intpol = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::dedge(bool B) { CHOPCONF_register.dedge = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::diss2g(bool B) { CHOPCONF_register.diss2g = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
void TMC2209::diss2vs(bool B) { CHOPCONF_register.diss2vs = B; write(TMC2209_n::CHOPCONF_t::address, CHOPCONF_register.sr); }
uint8_t TMC2209::toff() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.toff; }
uint8_t TMC2209::hstrt() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.hstrt; }
uint8_t TMC2209::hend() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.hend; }
uint8_t TMC2209::tbl() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.tbl; }
bool TMC2209::vsense() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.vsense; }
uint8_t TMC2209::mres() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.mres; }
bool TMC2209::intpol() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.intpol; }
bool TMC2209::dedge() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.dedge; }
bool TMC2209::diss2g() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.diss2g; }
bool TMC2209::diss2vs() { TMC2209_n::CHOPCONF_t r{0}; r.sr = CHOPCONF(); return r.diss2vs; }

// --- DRV_STATUS ---
uint32_t TMC2209::DRV_STATUS() { return read(TMC2209_n::DRV_STATUS_t::address); }
bool TMC2209::otpw() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.otpw; }
bool TMC2209::ot() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.ot; }
bool TMC2209::s2ga() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.s2ga; }
bool TMC2209::s2gb() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.s2gb; }
bool TMC2209::s2vsa() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.s2vsa; }
bool TMC2209::s2vsb() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.s2vsb; }
bool TMC2209::ola() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.ola; }
bool TMC2209::olb() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.olb; }
bool TMC2209::t120() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.t120; }
bool TMC2209::t143() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.t143; }
bool TMC2209::t150() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.t150; }
bool TMC2209::t157() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.t157; }
uint16_t TMC2209::cs_actual() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.cs_actual; }
bool TMC2209::stealth() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.stealth; }
bool TMC2209::stst() { TMC2209_n::DRV_STATUS_t r{0}; r.sr = DRV_STATUS(); return r.stst; }

// --- PWMCONF ---
void TMC2209::PWMCONF(uint32_t input) { PWMCONF_register.sr = input; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
uint32_t TMC2209::PWMCONF() { return read(TMC2209_n::PWMCONF_t::address); }
void TMC2209::pwm_ofs(uint8_t B) { PWMCONF_register.pwm_ofs = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::pwm_grad(uint8_t B) { PWMCONF_register.pwm_grad = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::pwm_freq(uint8_t B) { PWMCONF_register.pwm_freq = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::pwm_autoscale(bool B) { PWMCONF_register.pwm_autoscale = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::pwm_autograd(bool B) { PWMCONF_register.pwm_autograd = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::freewheel(uint8_t B) { PWMCONF_register.freewheel = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::pwm_reg(uint8_t B) { PWMCONF_register.pwm_reg = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
void TMC2209::pwm_lim(uint8_t B) { PWMCONF_register.pwm_lim = B; write(TMC2209_n::PWMCONF_t::address, PWMCONF_register.sr); }
uint8_t TMC2209::pwm_ofs() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_ofs; }
uint8_t TMC2209::pwm_grad() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_grad; }
uint8_t TMC2209::pwm_freq() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_freq; }
bool TMC2209::pwm_autoscale() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_autoscale; }
bool TMC2209::pwm_autograd() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_autograd; }
uint8_t TMC2209::freewheel() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.freewheel; }
uint8_t TMC2209::pwm_reg() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_reg; }
uint8_t TMC2209::pwm_lim() { TMC2209_n::PWMCONF_t r{0}; r.sr = PWMCONF(); return r.pwm_lim; }

// --- PWM_SCALE ---
uint32_t TMC2209::PWM_SCALE() { return read(TMC2209_n::PWM_SCALE_t::address); }
uint8_t TMC2209::pwm_scale_sum() { TMC2209_n::PWM_SCALE_t r{0}; r.sr = PWM_SCALE(); return r.pwm_scale_sum; }
int16_t TMC2209::pwm_scale_auto() { TMC2209_n::PWM_SCALE_t r{0}; r.sr = PWM_SCALE(); return r.pwm_scale_auto; }

// --- PWM_AUTO ---
uint32_t TMC2209::PWM_AUTO() { return read(TMC2209_n::PWM_AUTO_t::address); }
uint8_t TMC2209::pwm_ofs_auto() { TMC2209_n::PWM_AUTO_t r{0}; r.sr = PWM_AUTO(); return r.pwm_ofs_auto; }
uint8_t TMC2209::pwm_grad_auto() { TMC2209_n::PWM_AUTO_t r{0}; r.sr = PWM_AUTO(); return r.pwm_grad_auto; }

// --- Logic Wrappers ---
uint16_t TMC2209::cs2rms(uint8_t CS) {
    return (float)(CS + 1) / 32.0 * (vsense() ? 0.180 : 0.325) / (Rsense + 0.02) / 1.41421 * 1000;
}

void TMC2209::rms_current(uint16_t mA) {
    uint8_t CS = 32.0 * 1.41421 * mA / 1000.0 * (Rsense + 0.02) / 0.325 - 1;
    if (CS < 16) {
        vsense(true);
        CS = 32.0 * 1.41421 * mA / 1000.0 * (Rsense + 0.02) / 0.180 - 1;
    } else {
        vsense(false);
    }
    if (CS > 31) CS = 31;
    irun(CS);
    ihold(CS * _holdMultiplier);
}

void TMC2209::rms_current(uint16_t mA, float hold_multiplier) {
    _holdMultiplier = hold_multiplier;
    rms_current(mA);
}

uint16_t TMC2209::rms_current() {
    return cs2rms(irun());
}

void TMC2209::microsteps(uint16_t ms) {
    switch(ms) {
        case 256: mres(0); break;
        case 128: mres(1); break;
        case 64: mres(2); break;
        case 32: mres(3); break;
        case 16: mres(4); break;
        case 8: mres(5); break;
        case 4: mres(6); break;
        case 2: mres(7); break;
        case 0: mres(8); break;
        default: break;
    }
}

uint16_t TMC2209::microsteps() {
    switch(mres()) {
        case 0: return 256;
        case 1: return 128;
        case 2: return 64;
        case 3: return 32;
        case 4: return 16;
        case 5: return 8;
        case 6: return 4;
        case 7: return 2;
        case 8: return 0;
    }
    return 0;
}

void TMC2209::blank_time(uint8_t value) {
    switch (value) {
        case 16: tbl(0b00); break;
        case 24: tbl(0b01); break;
        case 36: tbl(0b10); break;
        case 54: tbl(0b11); break;
    }
}

uint8_t TMC2209::blank_time() {
    switch (tbl()) {
        case 0b00: return 16;
        case 0b01: return 24;
        case 0b10: return 36;
        case 0b11: return 54;
    }
    return 0;
}

void TMC2209::hysteresis_end(int8_t value) { hend(value + 3); }
int8_t TMC2209::hysteresis_end() { return hend() - 3; }
void TMC2209::hysteresis_start(uint8_t value) { hstrt(value - 1); }
uint8_t TMC2209::hysteresis_start() { return hstrt() + 1; }