#pragma once

#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_err.h"

// Use packing to ensure bitfields align exactly as the hardware expects
#pragma pack(push, 1)

namespace TMC2209_n {
    struct GCONF_t {
        constexpr static uint8_t address = 0x00;
        union {
            uint16_t sr : 10;
            struct {
                bool i_scale_analog : 1;
                bool internal_rsense : 1;
                bool en_spreadcycle : 1;
                bool shaft : 1;
                bool index_otpw : 1;
                bool index_step : 1;
                bool pdn_disable : 1;
                bool mstep_reg_select : 1;
                bool multistep_filt : 1;
                bool test_mode : 1;
            };
        };
    };

    struct GSTAT_t {
        constexpr static uint8_t address = 0x01;
        union {
            uint8_t sr : 3;
            struct {
                bool reset : 1;
                bool drv_err : 1;
                bool uv_cp : 1;
            };
        };
    };

    struct IFCNT_t {
        constexpr static uint8_t address = 0x02;
        uint8_t sr;
    };

    struct SLAVECONF_t {
        constexpr static uint8_t address = 0x03;
        union {
            uint16_t sr : 12;
            struct {
                uint8_t : 8;
                uint8_t senddelay : 4;
            };
        };
    };

    struct IOIN_t {
        constexpr static uint8_t address = 0x06;
        union {
            uint32_t sr;
            struct {
                bool enn : 1;
                bool : 1;
                bool ms1 : 1;
                bool ms2 : 1;
                bool diag : 1;
                bool : 1;
                bool pdn_uart : 1;
                bool step : 1;
                bool spread_en : 1;
                bool dir : 1;
                uint16_t : 14;
                uint8_t version : 8;
            };
        };
    };

    struct IHOLD_IRUN_t {
        constexpr static uint8_t address = 0x10;
        union {
            uint32_t sr : 20;
            struct {
                uint8_t ihold : 5;
                uint8_t : 3;
                uint8_t irun : 5;
                uint8_t : 3;
                uint8_t iholddelay : 4;
            };
        };
    };

    struct TPOWERDOWN_t {
        constexpr static uint8_t address = 0x11;
        uint8_t sr;
    };

    struct TSTEP_t {
        constexpr static uint8_t address = 0x12;
        uint32_t sr;
    };

    struct TPWMTHRS_t {
        constexpr static uint8_t address = 0x13;
        uint32_t sr;
    };

    struct TCOOLTHRS_t {
        constexpr static uint8_t address = 0x14;
        uint32_t sr;
    };

    struct VACTUAL_t {
        constexpr static uint8_t address = 0x22;
        uint32_t sr;
    };

    struct SGTHRS_t {
        constexpr static uint8_t address = 0x40;
        uint8_t sr;
    };

    struct SG_RESULT_t {
        constexpr static uint8_t address = 0x41;
        uint16_t sr;
    };

    struct COOLCONF_t {
        constexpr static uint8_t address = 0x42;
        union {
            uint16_t sr;
            struct {
                uint8_t semin : 4;
                uint8_t : 1;
                uint8_t seup : 2;
                uint8_t : 1;
                uint8_t semax : 4;
                uint8_t : 1;
                uint8_t sedn : 2;
                bool seimin : 1;
            };
        };
    };

    struct MSCNT_t {
        constexpr static uint8_t address = 0x6A;
        uint16_t sr;
    };

    struct MSCURACT_t {
        constexpr static uint8_t address = 0x6B;
        union {
            uint32_t sr : 25;
            struct {
                int16_t cur_a : 9;
                uint8_t : 7;
                int16_t cur_b : 9;
            };
        };
    };

    struct CHOPCONF_t {
        constexpr static uint8_t address = 0x6C;
        union {
            uint32_t sr;
            struct {
                uint8_t toff : 4;
                uint8_t hstrt : 3;
                uint8_t hend : 4;
                uint8_t : 4;
                uint8_t tbl : 2;
                bool vsense : 1;
                uint8_t : 6;
                uint8_t mres : 4;
                bool intpol : 1;
                bool dedge : 1;
                bool diss2g : 1;
                bool diss2vs : 1;
            };
        };
    };

    struct DRV_STATUS_t {
        constexpr static uint8_t address = 0x6F;
        union {
            uint32_t sr;
            struct {
                bool otpw : 1;
                bool ot : 1;
                bool s2ga : 1;
                bool s2gb : 1;
                bool s2vsa : 1;
                bool s2vsb : 1;
                bool ola : 1;
                bool olb : 1;
                bool t120 : 1;
                bool t143 : 1;
                bool t150 : 1;
                bool t157 : 1;
                uint8_t : 4;
                uint8_t cs_actual : 5;
                uint8_t : 3;
                uint8_t : 6;
                bool stealth : 1;
                bool stst : 1;
            };
        };
    };

    struct PWMCONF_t {
        constexpr static uint8_t address = 0x70;
        union {
            uint32_t sr;
            struct {
                uint8_t pwm_ofs : 8;
                uint8_t pwm_grad : 8;
                uint8_t pwm_freq : 2;
                bool pwm_autoscale : 1;
                bool pwm_autograd : 1;
                uint8_t freewheel : 2;
                uint8_t : 2;
                uint8_t pwm_reg : 4;
                uint8_t pwm_lim : 4;
            };
        };
    };

    struct PWM_SCALE_t {
        constexpr static uint8_t address = 0x71;
        union {
            uint32_t sr;
            struct {
                uint8_t pwm_scale_sum : 8;
                uint8_t : 8;
                int16_t pwm_scale_auto : 9;
            };
        };
    };

    struct PWM_AUTO_t {
        constexpr static uint8_t address = 0x72;
        union {
            uint32_t sr : 24;
            struct {
                uint8_t pwm_ofs_auto : 8;
                uint8_t : 8;
                uint8_t pwm_grad_auto : 8;
            };
        };
    };
}
#pragma pack(pop)

class TMC2209 {
public:
    TMC2209(uart_port_t uart_num, gpio_num_t tx_pin, gpio_num_t rx_pin, uint8_t addr = 0);

    // Setup & Comms
    esp_err_t begin(int baud_rate = 115200);
    void defaults();
    void push();
    bool test_connection();

    // --- General Configuration ---
    // rms_current logic from TMCStepper.cpp
    void rms_current(uint16_t mA);
    void rms_current(uint16_t mA, float hold_multiplier);
    uint16_t rms_current(); // Read back
    void hold_multiplier(float val) { _holdMultiplier = val; }
    float hold_multiplier() { return _holdMultiplier; }
    uint16_t cs2rms(uint8_t CS);

    // Helper functions
    void microsteps(uint16_t ms);
    uint16_t microsteps();
    void blank_time(uint8_t value);
    uint8_t blank_time();
    void hysteresis_end(int8_t value);
    int8_t hysteresis_end();
    void hysteresis_start(uint8_t value);
    uint8_t hysteresis_start();
    bool isEnabled();

    // --- GCONF ---
    void GCONF(uint32_t input);
    uint32_t GCONF();
    void I_scale_analog(bool B);
    void internal_Rsense(bool B);
    void en_spreadCycle(bool B);
    void shaft(bool B);
    void index_otpw(bool B);
    void index_step(bool B);
    void pdn_disable(bool B);
    void mstep_reg_select(bool B);
    void multistep_filt(bool B);
    bool I_scale_analog();
    bool internal_Rsense();
    bool en_spreadCycle();
    bool shaft();
    bool index_otpw();
    bool index_step();
    bool pdn_disable();
    bool mstep_reg_select();
    bool multistep_filt();

    // --- GSTAT ---
    void GSTAT(uint8_t input);
    uint8_t GSTAT();
    bool reset();
    bool drv_err();
    bool uv_cp();

    // --- IFCNT ---
    uint8_t IFCNT();

    // --- SLAVECONF ---
    void SLAVECONF(uint16_t input);
    uint16_t SLAVECONF();
    void senddelay(uint8_t B);
    uint8_t senddelay();

    // --- IOIN ---
    uint32_t IOIN();
    bool enn();
    bool ms1();
    bool ms2();
    bool diag();
    bool pdn_uart();
    bool step();
    bool spread_en();
    bool dir();
    uint8_t version();

    // --- IHOLD_IRUN ---
    void IHOLD_IRUN(uint32_t input);
    uint32_t IHOLD_IRUN();
    void ihold(uint8_t B);
    void irun(uint8_t B);
    void iholddelay(uint8_t B);
    uint8_t ihold();
    uint8_t irun();
    uint8_t iholddelay();

    // --- TPOWERDOWN ---
    void TPOWERDOWN(uint8_t input);
    uint8_t TPOWERDOWN();

    // --- TSTEP ---
    uint32_t TSTEP();

    // --- TPWMTHRS ---
    void TPWMTHRS(uint32_t input);
    uint32_t TPWMTHRS();

    // --- TCOOLTHRS ---
    void TCOOLTHRS(uint32_t input);
    uint32_t TCOOLTHRS();

    // --- VACTUAL ---
    void VACTUAL(uint32_t input);
    uint32_t VACTUAL();

    // --- SGTHRS ---
    void SGTHRS(uint8_t input);
    uint8_t SGTHRS();

    // --- SG_RESULT ---
    uint16_t SG_RESULT();

    // --- COOLCONF ---
    void COOLCONF(uint16_t input);
    uint16_t COOLCONF();
    void semin(uint8_t B);
    void seup(uint8_t B);
    void semax(uint8_t B);
    void sedn(uint8_t B);
    void seimin(bool B);
    uint8_t semin();
    uint8_t seup();
    uint8_t semax();
    uint8_t sedn();
    bool seimin();

    // --- MSCNT ---
    uint16_t MSCNT();

    // --- MSCURACT ---
    uint32_t MSCURACT();
    int16_t cur_a();
    int16_t cur_b();

    // --- CHOPCONF ---
    void CHOPCONF(uint32_t input);
    uint32_t CHOPCONF();
    void toff(uint8_t B);
    void hstrt(uint8_t B);
    void hend(uint8_t B);
    void tbl(uint8_t B);
    void vsense(bool B);
    void mres(uint8_t B);
    void intpol(bool B);
    void dedge(bool B);
    void diss2g(bool B);
    void diss2vs(bool B);
    uint8_t toff();
    uint8_t hstrt();
    uint8_t hend();
    uint8_t tbl();
    bool vsense();
    uint8_t mres();
    bool intpol();
    bool dedge();
    bool diss2g();
    bool diss2vs();

    // --- DRV_STATUS ---
    uint32_t DRV_STATUS();
    bool otpw();
    bool ot();
    bool s2ga();
    bool s2gb();
    bool s2vsa();
    bool s2vsb();
    bool ola();
    bool olb();
    bool t120();
    bool t143();
    bool t150();
    bool t157();
    uint16_t cs_actual();
    bool stealth();
    bool stst();

    // --- PWMCONF ---
    void PWMCONF(uint32_t input);
    uint32_t PWMCONF();
    void pwm_ofs(uint8_t B);
    void pwm_grad(uint8_t B);
    void pwm_freq(uint8_t B);
    void pwm_autoscale(bool B);
    void pwm_autograd(bool B);
    void freewheel(uint8_t B);
    void pwm_reg(uint8_t B);
    void pwm_lim(uint8_t B);
    uint8_t pwm_ofs();
    uint8_t pwm_grad();
    uint8_t pwm_freq();
    bool pwm_autoscale();
    bool pwm_autograd();
    uint8_t freewheel();
    uint8_t pwm_reg();
    uint8_t pwm_lim();

    // --- PWM_SCALE ---
    uint32_t PWM_SCALE();
    uint8_t pwm_scale_sum();
    int16_t pwm_scale_auto();

    // --- PWM_AUTO ---
    uint32_t PWM_AUTO();
    uint8_t pwm_ofs_auto();
    uint8_t pwm_grad_auto();

    // Internal Registers (Public for debug/access)
    TMC2209_n::GCONF_t GCONF_register = {{.sr=0}};
    TMC2209_n::SLAVECONF_t SLAVECONF_register = {{.sr=0}};
    TMC2209_n::IHOLD_IRUN_t IHOLD_IRUN_register = {{.sr=0}};
    TMC2209_n::TPOWERDOWN_t TPOWERDOWN_register = {.sr=0};
    TMC2209_n::TPWMTHRS_t TPWMTHRS_register = {.sr=0};
    TMC2209_n::TCOOLTHRS_t TCOOLTHRS_register = {.sr=0};
    TMC2209_n::VACTUAL_t VACTUAL_register = {.sr=0};
    TMC2209_n::SGTHRS_t SGTHRS_register = {.sr=0};
    TMC2209_n::COOLCONF_t COOLCONF_register = {{.sr=0}};
    TMC2209_n::CHOPCONF_t CHOPCONF_register = {{.sr=0}};
    TMC2209_n::PWMCONF_t PWMCONF_register = {{.sr=0}};

private:
    uart_port_t _uart_num;
    gpio_num_t _tx_pin;
    gpio_num_t _rx_pin;
    uint8_t _addr;
    float Rsense = 0.11f;
    float _holdMultiplier = 0.5f;

    void write(uint8_t reg, uint32_t data);
    uint32_t read(uint8_t reg);
    uint8_t calcCRC(uint8_t* datagram, uint8_t len);
};