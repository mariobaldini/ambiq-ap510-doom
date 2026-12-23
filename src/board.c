#include "am_mcu_apollo.h"
#include "am_util.h"

#include "board.h"

#define STIMER_HZ 6000000u
#define PIN_SWO 28

static uint32_t last_count;
static uint64_t wrapped;

void board_init(void)
{
    am_hal_pwrctrl_temp_thresh_t thresholds;

    SCB->CCR |= SCB_CCR_LOB_Msk;
    __DSB();
    __ISB();

    am_hal_pwrctrl_low_power_init();
    am_hal_pwrctrl_control(AM_HAL_PWRCTRL_CONTROL_SIMOBUCK_INIT, NULL);
    am_hal_pwrctrl_temp_update(25.0f, &thresholds);

    am_hal_cachectrl_icache_enable();
    am_hal_cachectrl_dcache_enable(true);
}

void board_swo_init(void)
{
    am_hal_gpio_pincfg_t swo = {0};

    am_hal_itm_parameters_set(AM_HAL_TPIU_BAUD_1M);
    am_hal_itm_enable();
    swo.GP.cfg_b.uFuncSel = AM_HAL_PIN_28_SWO;
    swo.GP.cfg_b.eDriveStrength = AM_HAL_GPIO_PIN_DRIVESTRENGTH_0P5X;
    am_hal_gpio_pinconfig(PIN_SWO, swo);
    am_util_stdio_printf_init(am_hal_itm_print);
}

void board_timer_init(void)
{
    am_hal_stimer_config(AM_HAL_STIMER_CFG_CLEAR | AM_HAL_STIMER_CFG_FREEZE);
    am_hal_stimer_config(AM_HAL_STIMER_HFRC_6MHZ | AM_HAL_STIMER_CFG_RUN | AM_HAL_STIMER_CFG_THAW |
                         AM_HAL_STIMER_CFG_COMPARE_A_ENABLE);
    last_count = am_hal_stimer_counter_get();

    // Compare A ends board_sleep_until_us().
    am_hal_stimer_int_clear(AM_HAL_STIMER_INT_COMPAREA);
    am_hal_stimer_int_enable(AM_HAL_STIMER_INT_COMPAREA);
    NVIC_ClearPendingIRQ(STIMER_CMPR0_IRQn);
    NVIC_EnableIRQ(STIMER_CMPR0_IRQn);
}

void am_stimer_cmpr0_isr(void)
{
    am_hal_stimer_int_clear(AM_HAL_STIMER_INT_COMPAREA);
}

// The 32-bit counter wraps every ~716 s at 6 MHz; Doom polls far more often than that, so one wrap check per read is enough.
static uint64_t ticks(void)
{
    uint32_t now = am_hal_stimer_counter_get();

    if (now < last_count)
    {
        wrapped += 1ull << 32;
    }
    last_count = now;
    return wrapped + now;
}

uint64_t board_ticks_us(void)
{
    return ticks() / (STIMER_HZ / 1000000u);
}

uint32_t board_ticks_ms(void)
{
    return (uint32_t)(ticks() / (STIMER_HZ / 1000u));
}

// The core stopped (WFI, normal sleep) until end_us: compare A wakes it, and so does any other interrupt, after which
// it sleeps again. Interrupts stay masked from setting the compare to the WFI, so a compare that comes first is left
// pending and ends the WFI at once instead of being missed; its handler runs after.
void board_sleep_until_us(uint64_t end_us)
{
    uint64_t now;

    while ((now = board_ticks_us()) < end_us)
    {
        uint32_t primask = __get_PRIMASK();

        __disable_irq();
        am_hal_stimer_compare_delta_set(0, (uint32_t)((end_us - now) * (STIMER_HZ / 1000000u)));
        am_hal_sysctrl_sleep(AM_HAL_SYSCTRL_SLEEP_NORMAL);
        __set_PRIMASK(primask);
    }
}

void board_delay_ms(uint32_t ms)
{
    uint64_t end = board_ticks_us() + (uint64_t)ms * 1000u;

    while (board_ticks_us() < end)
    {
    }
}
