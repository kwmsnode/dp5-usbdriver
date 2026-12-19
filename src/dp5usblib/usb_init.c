#include <stdint.h>
#include "usb_init.h"

#ifndef DP5_USE_USB1
#define DP5_USE_USB1 0
#endif
#if DP5_USE_USB1 == 0
#define USBF_BASE 0xA4D80000UL
#define CPG_MSTPCR2_USB_STOP (1UL << 20)
#elif DP5_USE_USB1 == 1
#define USBF_BASE 0xA4D90000UL
#define CPG_MSTPCR2_USB_STOP (1UL << 21)
#else
#error "DP5_USE_USB1 must be 0 or 1"
#endif
#define USB_REG16(offset) (*(volatile uint16_t *)(USBF_BASE + (offset)))
#define MMIO8(address) (*(volatile uint8_t *)(uintptr_t)(address))
#define MMIO16(address) (*(volatile uint16_t *)(uintptr_t)(address))
#define MMIO32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define REG_SYSCFG0 0x00u
#define REG_BUSWAIT 0x02u
#define REG_DVSTCTR0 0x08u
#define REG_CFIFO 0x14u
#define REG_CFIFOSEL 0x20u
#define REG_CFIFOCTR 0x22u
#define REG_INTENB0 0x30u
#define REG_BRDYENB 0x36u
#define REG_NRDYENB 0x38u
#define REG_BEMPENB 0x3Au
#define REG_NRDYSTS 0x48u
#define REG_BEMPSTS 0x4Au
#define REG_INTSTS0 0x40u
#define REG_DCPCFG 0x5Cu
#define REG_DCPMAXP 0x5Eu
#define REG_DCPCTR 0x60u
#define REG_NOR_USB_INIT_C2 0xC2u
#define SYSCFG0_USBE 0x0001u
#define SYSCFG0_DPRPU 0x0010u
#define SYSCFG0_HSE 0x0080u
#define SYSCFG0_SCKE 0x0400u
#define CFIFOSEL_ISEL 0x0020u
#define CFIFOSEL_BIGEND 0x0100u
#define CFIFOSEL_MBW 0x0400u
#define CFIFOCTR_FRDY 0x2000u
#define CFIFOCTR_BCLR 0x4000u
#define USB_MPS_EP0 64u
#define USB_ENABLE_HIGH_SPEED 1u
#define CPG_USBCLKCR_ADDR 0xA4150014UL
#define CPG_USBCLKCR_USB_STOP (1UL << 8)
#define INTSTS0_VALID 0x0008u
#define INTSTS0_BRDY 0x0100u
#define INTSTS0_CTRT 0x0800u
#define INTSTS0_BEMP 0x0400u
#define INTSTS0_DVST 0x1000u
#define INTSTS0_SOFR 0x2000u
#define INTSTS0_VBINT 0x8000u
#define PIPECTR_PID_NAK 0x0000u
#define PIPECTR_PID_BUF 0x0001u
#define PIPECTR_SQCLR 0x0100u
#define PIPECTR_ACLRM 0x0200u
#define NOR_TIMER_ADDR 0xA44D00D8UL
#define NOR_TIMER_MASK 0x00FFFFFFUL
#define NOR_TIMER_TICKS_PER_UNIT 33u
#define CPG_DUMP_BASE 0xA4150000UL
#define CPG_DUMP_WORDS 25u
#define CPG_MSTPCR2_ADDR 0xA4150038UL
#define USB_INIT_STEP_CLOCK_GATES 2u
#define USB_INIT_STEP_PHY_CLOCK_WAIT 4u
#define USB_INIT_STEP_USBF_SCKE 5u
#define USB_INIT_STEP_USBF_CORE_ENABLE 6u
#define USB_INIT_STEP_DCP_FIFO_SELECT 7u
#define USB_INIT_STEP_DCP_FIFO_READY 8u
#define USB_INIT_STEP_NOR_TIMER_WAIT 9u
#define USB_INIT_STEP_DP5_PORT_CHECK 10u

extern void record_usb_init_failure(uint8_t step);
uint32_t cpg_before[CPG_DUMP_WORDS];
uint32_t cpg_after[CPG_DUMP_WORDS];
static uint32_t cpg_mstpcr2_before;
static void usb_clear_status(uint16_t bits) { USB_REG16(REG_INTSTS0) = (uint16_t)~bits; }
static uint8_t wait_fifo_ready(void) {
  uint32_t timeout = 100000u;
  while (timeout-- != 0u) if ((USB_REG16(REG_CFIFOCTR) & CFIFOCTR_FRDY) != 0u) return 1;
  return 0;
}
static uint8_t select_fifo(uint8_t pipe, uint8_t in_direction) {
  uint16_t value = (uint16_t)(pipe & 0x0Fu) | CFIFOSEL_BIGEND | CFIFOSEL_MBW;
  uint32_t timeout = 100000u;
  if (in_direction) value |= CFIFOSEL_ISEL;
  USB_REG16(REG_CFIFOSEL) = value;
  while (timeout-- != 0u) if ((USB_REG16(REG_CFIFOSEL) & 7u) == (pipe & 7u)) return wait_fifo_ready();
  return 0;
}
static uint8_t wait_phy_clock(void) {
  uint8_t previous = (uint8_t)(MMIO8(0xA413FEC0UL) & 1u);
  uint8_t transitions = 0;
  uint32_t timeout = 1000000u;

  while (transitions < 14u && timeout-- != 0u) {
    uint8_t current = (uint8_t)(MMIO8(0xA413FEC0UL) & 1u);
    if (current != previous) {
      previous = current;
      ++transitions;
    }
  }
  return transitions == 14u;
}

static uint8_t wait_nor_timer_units(uint16_t units) {
  uint16_t unit;

  for (unit = 0; unit < units; ++unit) {
    uint32_t previous = MMIO32(NOR_TIMER_ADDR) & NOR_TIMER_MASK;
    uint32_t timeout = 1000000u;
    uint8_t reached = 0;

    while (timeout-- != 0u) {
      uint32_t current = MMIO32(NOR_TIMER_ADDR) & NOR_TIMER_MASK;
      uint32_t elapsed = (previous - current) & NOR_TIMER_MASK;

      if (elapsed >= NOR_TIMER_TICKS_PER_UNIT) {
        reached = 1;
        break;
      }
    }
    if (!reached) return 0;
  }
  return 1;
}

static uint8_t wait_dp5_usb_mode(void) {
  uint8_t attempt;

  for (attempt = 0; attempt < 10u; ++attempt) {
    if ((MMIO8(0xA4050162UL) & 0x02u) == 0u) return 0;
    if (!wait_nor_timer_units(10u)) return 2;
  }
  return 1;
}

static void capture_cpg_dump(uint32_t *values) {
  uint8_t index;

  for (index = 0; index < CPG_DUMP_WORDS; ++index) {
    values[index] = MMIO32(CPG_DUMP_BASE + (uint32_t)index * 4u);
  }
}

static uint8_t usb_board_init_dp5(uint8_t preserve_os_state) {
  uint16_t expected_syscfg0 = SYSCFG0_SCKE | SYSCFG0_USBE;

#if USB_ENABLE_HIGH_SPEED
  expected_syscfg0 |= SYSCFG0_HSE;
#endif

  if (preserve_os_state) {
    capture_cpg_dump(cpg_before);
    cpg_mstpcr2_before = MMIO32(CPG_MSTPCR2_ADDR);
    cpg_before[(CPG_MSTPCR2_ADDR - CPG_DUMP_BASE) / 4u] =
        cpg_mstpcr2_before;

    USB_REG16(REG_SYSCFG0) |= SYSCFG0_SCKE;
    if ((USB_REG16(REG_SYSCFG0) & SYSCFG0_SCKE) == 0u) {
      capture_cpg_dump(cpg_after);
      record_usb_init_failure(USB_INIT_STEP_USBF_SCKE);
      return 0;
    }
    if (!wait_phy_clock()) {
      capture_cpg_dump(cpg_after);
      record_usb_init_failure(USB_INIT_STEP_PHY_CLOCK_WAIT);
      return 0;
    }

    USB_REG16(REG_SYSCFG0) |= SYSCFG0_USBE;
#if USB_ENABLE_HIGH_SPEED
    USB_REG16(REG_SYSCFG0) |= SYSCFG0_HSE;
#endif
    capture_cpg_dump(cpg_after);
    if ((USB_REG16(REG_SYSCFG0) & expected_syscfg0) != expected_syscfg0) {
      record_usb_init_failure(USB_INIT_STEP_USBF_CORE_ENABLE);
      return 0;
    }
    return 1;
  }

  /* DP5 uses the USB connection-control register, not the DP3/DP4 power GPIOs. */
  capture_cpg_dump(cpg_before);
  MMIO16(0xA4050180UL) &= 0xFF3Fu;
  MMIO16(0xA4050182UL) &= 0x3FFFu;
  MMIO16(0xA40501D4UL) = 0;

  MMIO32(CPG_USBCLKCR_ADDR) &= ~CPG_USBCLKCR_USB_STOP;
  if ((MMIO32(CPG_USBCLKCR_ADDR) & CPG_USBCLKCR_USB_STOP) != 0u) {
    record_usb_init_failure(USB_INIT_STEP_CLOCK_GATES);
    return 0;
  }
  if (!wait_phy_clock()) {
    record_usb_init_failure(USB_INIT_STEP_PHY_CLOCK_WAIT);
    return 0;
  }

  cpg_mstpcr2_before = MMIO32(CPG_MSTPCR2_ADDR);
  cpg_before[(CPG_MSTPCR2_ADDR - CPG_DUMP_BASE) / 4u] =
      cpg_mstpcr2_before;
  MMIO32(CPG_MSTPCR2_ADDR) =
      cpg_mstpcr2_before & ~CPG_MSTPCR2_USB_STOP;

  {
    uint8_t mode_check = wait_dp5_usb_mode();
    if (mode_check == 0u) {
      record_usb_init_failure(USB_INIT_STEP_DP5_PORT_CHECK);
      return 0;
    }
    if (mode_check == 2u) {
      record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
      return 0;
    }
  }

  MMIO16(0xA40501D4UL) = 0x0600u;
  MMIO8(0xA40800A4UL) = 0x02u;
  MMIO8(0xA4080094UL) = 0x30u;
  MMIO16(0xA4080014UL) =
      (uint16_t)((MMIO16(0xA4080014UL) & 0xFF0Fu) | 0xFFD0u);
  MMIO16(0xA4080010UL) =
      (uint16_t)((MMIO16(0xA4080010UL) & 0x0FFFu) | 0x8000u);

  capture_cpg_dump(cpg_after);
  if ((MMIO8(0xA40800A4UL) & 0x02u) == 0u ||
      (MMIO8(0xA4080094UL) & 0x30u) != 0x30u ||
      (MMIO16(0xA4080014UL) & 0xFFF0u) != 0xFFD0u ||
      (MMIO16(0xA4080010UL) & 0xF000u) != 0x8000u ||
      (MMIO32(CPG_MSTPCR2_ADDR) & CPG_MSTPCR2_USB_STOP) != 0u ||
      (MMIO32(CPG_USBCLKCR_ADDR) & CPG_USBCLKCR_USB_STOP) != 0u) {
    record_usb_init_failure(USB_INIT_STEP_CLOCK_GATES);
    return 0;
  }

  if (!wait_nor_timer_units(100u)) {
    record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
    return 0;
  }

  USB_REG16(REG_BUSWAIT) = 0x0004u;
  USB_REG16(REG_SYSCFG0) = 0;
  if (!wait_nor_timer_units(1u)) {
    record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
    return 0;
  }
  USB_REG16(REG_SYSCFG0) = SYSCFG0_SCKE;
  if ((USB_REG16(REG_SYSCFG0) & SYSCFG0_SCKE) == 0u) {
    record_usb_init_failure(USB_INIT_STEP_USBF_SCKE);
    return 0;
  }
  if (!wait_nor_timer_units(10u)) {
    record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
    return 0;
  }

  USB_REG16(REG_SYSCFG0) = SYSCFG0_SCKE | SYSCFG0_USBE;
  if (!wait_nor_timer_units(1u)) {
    record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
    return 0;
  }
  USB_REG16(REG_NOR_USB_INIT_C2) = 0x0020u;
#if USB_ENABLE_HIGH_SPEED
  USB_REG16(REG_SYSCFG0) =
      SYSCFG0_SCKE | SYSCFG0_USBE | SYSCFG0_HSE;
#endif
  if ((USB_REG16(REG_SYSCFG0) & expected_syscfg0) != expected_syscfg0) {
    record_usb_init_failure(USB_INIT_STEP_USBF_CORE_ENABLE);
    return 0;
  }

  return 1;
}

static uint8_t usb_controller_init(void) {
  USB_REG16(REG_DCPCFG) = 0;
  USB_REG16(REG_DCPMAXP) = USB_MPS_EP0;

  if (!select_fifo(0, 1)) {
    record_usb_init_failure(USB_INIT_STEP_DCP_FIFO_SELECT);
    return 0;
  }
  USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
  if (!wait_fifo_ready()) {
    record_usb_init_failure(USB_INIT_STEP_DCP_FIFO_READY);
    return 0;
  }

  USB_REG16(REG_DVSTCTR0) = 0x0020u; /* DP5 UACT: required for IN responses. */
  USB_REG16(REG_INTENB0) = 0;
  USB_REG16(REG_BRDYENB) = 0;
  USB_REG16(REG_NRDYENB) = 0x0004u;
  USB_REG16(REG_BEMPENB) = 0;
  usb_clear_status(INTSTS0_VBINT | INTSTS0_SOFR | INTSTS0_DVST |
                   INTSTS0_CTRT | INTSTS0_BEMP | INTSTS0_VALID);
  USB_REG16(REG_NRDYSTS) = (uint16_t)~0x0004u;
  USB_REG16(REG_BEMPSTS) = (uint16_t)~0x0005u;
  USB_REG16(REG_INTENB0) = 0x9F00u;
  USB_REG16(REG_BEMPENB) = 0x0005u;
  if (!wait_nor_timer_units(1u)) {
    record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
    return 0;
  }
  USB_REG16(REG_SYSCFG0) |= SYSCFG0_DPRPU;
  MMIO16(0xA40501D4UL) = 0x0600u;
  return 1;
}

uint8_t usb_init(uint8_t preserve_os_state) {
  if (!usb_board_init_dp5(preserve_os_state)) return 0;
  if (!preserve_os_state && !usb_controller_init()) return 0;

  if (preserve_os_state) {
    USB_REG16(REG_SYSCFG0) |= SYSCFG0_DPRPU;
    MMIO16(0xA40501D4UL) |= 0x0600u;
  }
  return 1;
}

