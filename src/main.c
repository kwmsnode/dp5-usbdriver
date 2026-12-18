#include <stdint.h>

#include <graphics/color.h>
#include <graphics/drawing.h>
#include <graphics/lcdc.h>
#include <graphics/text.h>
#include <sh4a/input/keypad.h>

#define SCREEN_WIDTH 528u
#define SCREEN_HEIGHT 320u

#ifndef DP5_USE_USB1
#define DP5_USE_USB1 0
#endif

/* USB1 selection changes the controller base and MSTP gate only. */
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
#define USB_REG8(offset) (*(volatile uint8_t *)(USBF_BASE + (offset)))
#define MMIO8(address) (*(volatile uint8_t *)(uintptr_t)(address))
#define MMIO16(address) (*(volatile uint16_t *)(uintptr_t)(address))
#define MMIO32(address) (*(volatile uint32_t *)(uintptr_t)(address))

static uint32_t usb_irq_save_and_disable(void) {
  uint32_t saved_sr;
  uint32_t masked_sr;
  uint32_t imask = 0xF0u;

  __asm__ volatile("stc sr, %0\n\t"
                   "mov %0, %1\n\t"
                   "or %2, %1\n\t"
                   "ldc %1, sr"
                   : "=&r"(saved_sr), "=&r"(masked_sr)
                   : "r"(imask)
                   : "memory");
  return saved_sr;
}

static void usb_irq_restore(uint32_t saved_sr) {
  __asm__ volatile("ldc %0, sr" : : "r"(saved_sr) : "memory");
}

#define REG_SYSCFG0 0x00u
#define REG_BUSWAIT 0x02u
#define REG_DVSTCTR0 0x08u
#define REG_CFIFO 0x14u
#define REG_CFIFOSEL 0x20u
#define REG_CFIFOCTR 0x22u
#define REG_BRDYSTS 0x46u
#define REG_BEMPSTS 0x004Au
#define REG_INTENB0 0x30u
#define REG_INTENB1 0x32u
#define REG_BRDYENB 0x36u
#define REG_NRDYENB 0x38u
#define REG_BEMPENB 0x3Au
#define REG_SOFCFG 0x3Cu
#define REG_INTSTS0 0x40u
#define REG_USBREQ 0x54u
#define REG_USBVAL 0x56u
#define REG_USBINDX 0x58u
#define REG_USBLENG 0x5Au
#define REG_DCPCFG 0x5Cu
#define REG_DCPMAXP 0x5Eu
#define REG_DCPCTR 0x60u
#define REG_PIPESEL 0x64u
#define REG_PIPECFG 0x68u
#define REG_PIPEBUF 0x6Au
#define REG_PIPEMAXP 0x6Cu
#define REG_PIPE1CTR 0x70u
#define REG_PIPE2CTR 0x72u
#define REG_NOR_USB_INIT_C2 0xC2u

#define SYSCFG0_USBE 0x0001u
#define SYSCFG0_DPRPU 0x0010u
#define SYSCFG0_HSE 0x0080u
#define SYSCFG0_SCKE 0x0400u
#define CFIFOSEL_ISEL 0x0020u
#define CFIFOSEL_BIGEND 0x0100u
#define CFIFOSEL_MBW 0x0400u
#define CFIFOCTR_DTLN 0x0FFFu
#define CFIFOCTR_FRDY 0x2000u
#define CFIFOCTR_BCLR 0x4000u
#define CFIFOCTR_BVAL 0x8000u

#define INTSTS0_VALID 0x0008u
#define INTSTS0_BRDY 0x0100u
#define INTSTS0_CTRT 0x0800u
#define INTSTS0_BEMP 0x0400u
#define INTSTS0_DVST 0x1000u
#define INTSTS0_SOFR 0x2000u
#define INTSTS0_VBINT 0x8000u

#define DCPCFG_DIR 0x0010u
#define DCPCTR_PID_MASK 0x0003u
#define DCPCTR_PID_NAK 0x0000u
#define DCPCTR_PID_BUF 0x0001u
#define DCPCTR_PID_STALL 0x0002u
#define DCPCTR_CCPL 0x0004u
#define DCPCTR_SQSET 0x0080u

#define PIPECTR_PID_MASK 0x0003u
#define PIPECTR_PID_NAK 0x0000u
#define PIPECTR_PID_BUF 0x0001u
#define PIPECTR_SQCLR 0x0100u
#define PIPECTR_ACLRM 0x0200u

#define USB_MPS_EP0 64u
#define USB_MPS_BULK_HS 512u
#define USB_MPS_BULK_FS 64u
#define USB_ENABLE_HIGH_SPEED 1u
#define CPG_USBCLKCR_ADDR 0xA4150014UL
#define CPG_USBCLKCR_USB_STOP (1UL << 8)
#define PREINIT_USBF_REG_COUNT 51u
#define PREINIT_PHY_REG_COUNT 4u
#define PREINIT_GPIO_REG_COUNT 11u
#define PREINIT_PAGE_COUNT 4u
#define USB_INIT_MODE_NORMAL 0u
#define USB_INIT_MODE_PRESERVE_OS 1u

#define TX_QUEUE_SIZE 1024u
#define TX_QUEUE_MASK (TX_QUEUE_SIZE - 1u)
#define DISPLAY_LINES 12u
#define DISPLAY_LINE_SIZE 64u

#define USB_VID_TEST 0xCAFEu
#define USB_PID_TEST 0x4000u
#define CPG_MSTPCR2_ADDR 0xA4150038UL
#define NOR_TIMER_ADDR 0xA44D00D8UL
#define NOR_TIMER_MASK 0x00FFFFFFUL
#define NOR_TIMER_TICKS_PER_UNIT 33u
#define CPG_DUMP_BASE 0xA4150000UL
#define CPG_DUMP_WORDS 25u

enum control_state {
  CTRL_IDLE,
  CTRL_IN_DATA,
  CTRL_IN_STATUS,
  CTRL_OUT_DATA
};

enum usb_init_step {
  USB_INIT_STEP_CLOCK_GATES = 2,
  USB_INIT_STEP_PIN_SELECTION = 3,
  USB_INIT_STEP_PHY_CLOCK_WAIT = 4,
  USB_INIT_STEP_USBF_SCKE = 5,
  USB_INIT_STEP_USBF_CORE_ENABLE = 6,
  USB_INIT_STEP_DCP_FIFO_SELECT = 7,
  USB_INIT_STEP_DCP_FIFO_READY = 8,
  USB_INIT_STEP_NOR_TIMER_WAIT = 9,
  USB_INIT_STEP_DP5_PORT_CHECK = 10
};

struct init_register_snapshot {
  const char *name;
  uint32_t address;
  uint32_t value;
  uint8_t width;
};

struct usb_init_diagnostic {
  uint8_t step;
  struct init_register_snapshot registers[16];
};

static struct usb_init_diagnostic usb_init_diagnostic;
static struct init_register_snapshot preinit_usbf[PREINIT_USBF_REG_COUNT];
static struct init_register_snapshot preinit_phy[PREINIT_PHY_REG_COUNT];
static struct init_register_snapshot preinit_gpio[PREINIT_GPIO_REG_COUNT];
static uint32_t cpg_before[CPG_DUMP_WORDS];
static uint32_t cpg_after[CPG_DUMP_WORDS];
static uint32_t cpg_mstpcr2_before;

static const uint8_t device_descriptor[] = {
  18, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, USB_MPS_EP0,
  (uint8_t)(USB_VID_TEST & 0xFFu), (uint8_t)(USB_VID_TEST >> 8),
  (uint8_t)(USB_PID_TEST & 0xFFu), (uint8_t)(USB_PID_TEST >> 8),
  0x00, 0x01, 1, 2, 3, 1
};

static const uint8_t device_qualifier_descriptor[] = {
  10, 0x06, 0x00, 0x02, 0xEF, 0x02, 0x01, USB_MPS_EP0, 1, 0
};

static const uint8_t language_descriptor[] = {4, 0x03, 0x09, 0x04};
static const char manufacturer_string[] = "Local test";
static const char product_string[] = "XD-A3800 CDC Echo";
static const char serial_string[] = "0001";

static uint8_t configuration_descriptor[75];
static uint8_t line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08};

static enum control_state control_state;
static const uint8_t *control_data;
static uint16_t control_length;
static uint16_t control_offset;
static uint8_t control_zlp_pending;
static uint16_t bulk_mps = USB_MPS_BULK_FS;
static uint16_t tx_head;
static uint16_t tx_tail;
static uint8_t tx_queue[TX_QUEUE_SIZE];
static uint8_t configured;
static uint8_t current_configuration;
static uint8_t interface_alt;
static uint32_t bus_reset_count;
static uint32_t setup_count;
static uint8_t last_request_type;
static uint8_t last_request_code;
static uint16_t last_request_value;
static uint8_t last_nonstandard_request_type;
static uint8_t last_nonstandard_request_code;
static uint16_t last_nonstandard_request_value;
static uint16_t last_nonstandard_request_length;
static uint8_t has_nonstandard_request;
static uint16_t debug_intsts0;
static uint16_t debug_dvstctr0;
static uint16_t debug_ep0_fifo_dtln;
static uint16_t debug_ep0_fifo_expected;
static uint8_t debug_ep0_bemp_seen;
static uint8_t debug_valid_before_buf;
static uint8_t debug_valid_after_clear;

static char display_lines[DISPLAY_LINES][DISPLAY_LINE_SIZE];
static char current_line[DISPLAY_LINE_SIZE];
static uint16_t current_line_length;
static uint8_t display_dirty = 1;
static uint8_t display_overflow;

static void usb_clear_status(uint16_t bits) {
  /* INTSTS0 is write-0-to-clear; do not use read-modify-write here. */
  USB_REG16(REG_INTSTS0) = (uint16_t)~bits;
}

static uint8_t clear_setup_valid_before_buf(void) {
  uint16_t status = USB_REG16(REG_INTSTS0);

  /* VALID belongs to INTSTS0, not DCPCTR; it is write-0-to-clear. */
  debug_valid_before_buf = (status & INTSTS0_VALID) != 0u;
  if (debug_valid_before_buf) {
    usb_clear_status(INTSTS0_VALID);
    status = USB_REG16(REG_INTSTS0);
  }
  debug_valid_after_clear = (status & INTSTS0_VALID) != 0u;
  display_dirty = 1;
  return !debug_valid_after_clear;
}

static uint8_t wait_fifo_ready(void) {
  uint32_t timeout = 100000u;

  while (timeout-- != 0u) {
    if ((USB_REG16(REG_CFIFOCTR) & CFIFOCTR_FRDY) != 0u) return 1;
  }
  return 0;
}

static uint8_t select_fifo(uint8_t pipe, uint8_t in_direction) {
  uint16_t value =
      (uint16_t)(pipe & 0x0Fu) | CFIFOSEL_BIGEND | CFIFOSEL_MBW;

  if (in_direction) value |= CFIFOSEL_ISEL;
  USB_REG16(REG_CFIFOSEL) = value;
  return wait_fifo_ready();
}

static uint8_t fifo_write_bytes(const uint8_t *data, uint16_t length) {
  uint16_t i;

  for (i = 0; (uint16_t)(i + 1u) < length; i = (uint16_t)(i + 2u)) {
    uint16_t word = (uint16_t)(((uint16_t)data[i] << 8) | data[i + 1u]);
    USB_REG16(REG_CFIFO) = word;
  }

  if ((length & 1u) != 0u) {
    uint16_t fifo_select = USB_REG16(REG_CFIFOSEL);
    USB_REG16(REG_CFIFOSEL) =
        (uint16_t)(fifo_select & (uint16_t)~CFIFOSEL_MBW);
    if (!wait_fifo_ready()) {
      USB_REG16(REG_CFIFOSEL) = fifo_select;
      return 0;
    }
    *(volatile uint8_t *)(USBF_BASE + REG_CFIFO) = data[length - 1u];
    USB_REG16(REG_CFIFOSEL) = fifo_select;
  }
  return 1;
}

static uint8_t fifo_read_bytes(uint8_t *data, uint16_t length) {
  uint16_t i;

  for (i = 0; (uint16_t)(i + 1u) < length; i = (uint16_t)(i + 2u)) {
    uint16_t word = USB_REG16(REG_CFIFO);
    data[i] = (uint8_t)(word >> 8);
    data[i + 1u] = (uint8_t)word;
  }

  if ((length & 1u) != 0u) {
    uint16_t fifo_select = USB_REG16(REG_CFIFOSEL);
    USB_REG16(REG_CFIFOSEL) =
        (uint16_t)(fifo_select & (uint16_t)~CFIFOSEL_MBW);
    if (!wait_fifo_ready()) {
      USB_REG16(REG_CFIFOSEL) = fifo_select;
      return 0;
    }
    data[length - 1u] = USB_REG8(REG_CFIFO);
    USB_REG16(REG_CFIFOSEL) = fifo_select;
  }
  return 1;
}

static void dcp_set_pid(uint16_t pid) {
  USB_REG16(REG_DCPCTR) = (uint16_t)(pid & DCPCTR_PID_MASK);
}

static void dcp_status_in(void) {
  uint16_t value;

  if (!clear_setup_valid_before_buf()) {
    dcp_set_pid(DCPCTR_PID_STALL);
    control_state = CTRL_IDLE;
    return;
  }

  value = USB_REG16(REG_DCPCTR);
  value = (uint16_t)((value & (uint16_t)~DCPCTR_PID_MASK) |
                     DCPCTR_CCPL | DCPCTR_PID_BUF);
  USB_REG16(REG_DCPCTR) = value;
  control_state = CTRL_IDLE;
}

static uint8_t dcp_arm_status_out(void) {
  if (!clear_setup_valid_before_buf()) return 0;

  control_state = CTRL_IN_STATUS;
  USB_REG16(REG_DCPCTR) = DCPCTR_CCPL | DCPCTR_PID_BUF;
  return 1;
}

static void dcp_stall(void) {
  USB_REG16(REG_DCPCFG) =
      (last_request_type & 0x80u) != 0u ? DCPCFG_DIR : 0u;
  dcp_set_pid(DCPCTR_PID_STALL);
  USB_REG16(REG_BRDYENB) &= (uint16_t)~0x0001u;
  USB_REG16(REG_BRDYSTS) = (uint16_t)~0x0001u;
  usb_clear_status(INTSTS0_BRDY);
  control_zlp_pending = 0;
  control_state = CTRL_IDLE;
}

static void configure_bulk_pipes(void) {
  uint8_t high_speed = (USB_REG16(REG_DVSTCTR0) & 0x0007u) == 3u;
  bulk_mps = high_speed ? USB_MPS_BULK_HS : USB_MPS_BULK_FS;

  USB_REG16(REG_PIPE1CTR) = PIPECTR_PID_NAK;
  USB_REG16(REG_PIPE2CTR) = PIPECTR_PID_NAK;

  USB_REG16(REG_PIPESEL) = 1u;
  USB_REG16(REG_PIPECFG) = 0x4001u;
  USB_REG16(REG_PIPEBUF) = 0x1C04u;
  USB_REG16(REG_PIPEMAXP) = bulk_mps;
  USB_REG16(REG_PIPE1CTR) = PIPECTR_ACLRM | PIPECTR_SQCLR;
  USB_REG16(REG_PIPE1CTR) = 0u; /* ★ACLRMを必ず0に戻す！ */

  USB_REG16(REG_PIPESEL) = 2u;
  USB_REG16(REG_PIPECFG) = 0x4012u;
  USB_REG16(REG_PIPEBUF) = 0x1C0Cu;
  USB_REG16(REG_PIPEMAXP) = bulk_mps;
  USB_REG16(REG_PIPE2CTR) = PIPECTR_ACLRM | PIPECTR_SQCLR;
  USB_REG16(REG_PIPE2CTR) = 0u; /* ★ACLRMを必ず0に戻す！ */

  USB_REG16(REG_PIPESEL) = 0u;
  USB_REG16(REG_PIPE1CTR) = PIPECTR_PID_BUF;
  USB_REG16(REG_PIPE2CTR) = PIPECTR_PID_BUF;
  configured = 1;
}

static void build_configuration_descriptor(uint8_t descriptor_type,
                                           uint8_t high_speed) {
  uint8_t i;
  uint16_t mps = high_speed ? USB_MPS_BULK_HS : USB_MPS_BULK_FS;

  static const uint8_t template_descriptor[75] = {
    9, 0x02, 75, 0, 2, 1, 0, 0x80, 50,
    8, 0x0B, 0, 2, 0x02, 0x02, 0x01, 0,
    9, 0x04, 0, 0, 1, 0x02, 0x02, 0x01, 0,
    5, 0x24, 0x00, 0x10, 0x01,
    5, 0x24, 0x01, 0x00, 1,
    4, 0x24, 0x02, 0x02,
    5, 0x24, 0x06, 0, 1,
    7, 0x05, 0x83, 0x03, 8, 0, 9,
    9, 0x04, 1, 0, 2, 0x0A, 0, 0, 0,
    7, 0x05, 0x82, 0x02, 64, 0, 0,
    7, 0x05, 0x01, 0x02, 64, 0, 0
  };

  for (i = 0; i < sizeof template_descriptor; ++i) {
    configuration_descriptor[i] = template_descriptor[i];
  }
  configuration_descriptor[1] = descriptor_type;
  configuration_descriptor[65] = (uint8_t)mps;
  configuration_descriptor[66] = (uint8_t)(mps >> 8);
  configuration_descriptor[72] = (uint8_t)mps;
  configuration_descriptor[73] = (uint8_t)(mps >> 8);
}

static uint16_t make_string_descriptor(const char *text, uint8_t *out) {
  uint16_t length = 2;
  uint16_t i;

  while (text[length / 2u - 1u] != '\0' && length < 252u) length += 2u;
  out[0] = (uint8_t)length;
  out[1] = 0x03;
  for (i = 0; i < (uint16_t)((length - 2u) / 2u); ++i) {
    out[2u + i * 2u] = (uint8_t)text[i];
    out[3u + i * 2u] = 0;
  }
  return length;
}

static uint16_t get_descriptor(uint8_t type, uint8_t index, uint8_t *scratch,
                               const uint8_t **data) {
  uint8_t high_speed = (USB_REG16(REG_DVSTCTR0) & 0x0007u) == 3u;

  switch (type) {
    case 0x01:
      *data = device_descriptor;
      return sizeof device_descriptor;
    case 0x02:
      build_configuration_descriptor(0x02, high_speed);
      *data = configuration_descriptor;
      return sizeof configuration_descriptor;
    case 0x03:
      if (index == 0) {
        *data = language_descriptor;
        return sizeof language_descriptor;
      }
      if (index == 1) {
        uint16_t length = make_string_descriptor(manufacturer_string, scratch);
        *data = scratch;
        return length;
      }
      if (index == 2) {
        uint16_t length = make_string_descriptor(product_string, scratch);
        *data = scratch;
        return length;
      }
      if (index == 3) {
        uint16_t length = make_string_descriptor(serial_string, scratch);
        *data = scratch;
        return length;
      }
      return 0;
    case 0x06:
      if (!USB_ENABLE_HIGH_SPEED) return 0;
      *data = device_qualifier_descriptor;
      return sizeof device_qualifier_descriptor;
    case 0x07:
      if (!USB_ENABLE_HIGH_SPEED) return 0;
      build_configuration_descriptor(0x07, (uint8_t)!high_speed);
      *data = configuration_descriptor;
      return sizeof configuration_descriptor;
    default:
      return 0;
  }
}

static uint8_t start_control_in(const uint8_t *data, uint16_t length,
                                uint16_t requested_length) {
  control_zlp_pending =
      length != 0u && length < requested_length &&
      (length % USB_MPS_EP0) == 0u;
  if (length > requested_length) length = requested_length;
  control_data = data;
  control_length = length;
  control_offset = 0;

  USB_REG16(REG_DCPCFG) = DCPCFG_DIR;
  control_state = CTRL_IN_DATA;
  if (length == 0) {
    dcp_status_in();
    return 1;
  }

  return 1;
}

static uint8_t dcp_send_next_packet(void) {
  uint16_t length;

  if (control_offset >= control_length) {
    if (control_zlp_pending) {
      dcp_set_pid(DCPCTR_PID_NAK);
      if (!select_fifo(0, 1)) return 0;
      USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
      if (!wait_fifo_ready()) return 0;
      USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BVAL;
      if (!clear_setup_valid_before_buf()) return 0;
      if (control_offset == 0u) {
        USB_REG16(REG_DCPCTR) = DCPCTR_SQSET | DCPCTR_PID_BUF;
      } else {
        USB_REG16(REG_DCPCTR) = DCPCTR_PID_BUF;
      }
      control_zlp_pending = 0;
      return 1;
    }

    USB_REG16(REG_DCPCFG) = 0;
    if (!dcp_arm_status_out()) return 0;
    return 1;
  }

  length = (uint16_t)(control_length - control_offset);
  if (length > USB_MPS_EP0) length = USB_MPS_EP0;

  dcp_set_pid(DCPCTR_PID_NAK);
  if (!select_fifo(0, 1)) return 0;
  USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
  if (!wait_fifo_ready()) return 0;
  if (!fifo_write_bytes(control_data + control_offset, length)) return 0;
  USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BVAL;
  debug_ep0_fifo_expected = length;
  debug_ep0_fifo_dtln =
      USB_REG16(REG_CFIFOCTR) & CFIFOCTR_DTLN;
  display_dirty = 1;
  if (!clear_setup_valid_before_buf()) return 0;
  if (control_offset == 0u) {
    USB_REG16(REG_DCPCTR) = DCPCTR_SQSET | DCPCTR_PID_BUF;
  } else {
    USB_REG16(REG_DCPCTR) = DCPCTR_PID_BUF;
  }
  control_offset = (uint16_t)(control_offset + length);
  return 1;
}

static uint8_t dcp_read_out_data(uint8_t *data, uint16_t capacity,
                                uint16_t *read_length) {
  uint16_t available;

  dcp_set_pid(DCPCTR_PID_NAK);
  if (!select_fifo(0, 0)) return 0;
  available = USB_REG16(REG_CFIFOCTR) & CFIFOCTR_DTLN;
  if (available > capacity) {
    USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
    *read_length = available;
    return 0;
  }
  if (available != 0 && !fifo_read_bytes(data, available)) {
    USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
    return 0;
  }
  USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
  *read_length = available;
  return 1;
}

static void configure_descriptor_reply(uint16_t value, uint16_t requested) {
  static uint8_t string_scratch[254];
  const uint8_t *data = 0;
  uint16_t length;

  length = get_descriptor((uint8_t)(value >> 8), (uint8_t)value,
                          string_scratch, &data);
  if (length == 0 || data == 0) {
    dcp_stall();
    return;
  }
  start_control_in(data, length, requested);
  if (!dcp_send_next_packet()) dcp_stall();
}

static void configure_control_status(void) {
  USB_REG16(REG_DCPCFG) = DCPCFG_DIR;
  dcp_status_in();
}

static void finish_line_coding_out(void) {
  uint16_t received = 0;

  if (!dcp_read_out_data(line_coding, sizeof line_coding, &received) ||
      received != sizeof line_coding) {
    dcp_stall();
    return;
  }

  USB_REG16(REG_BRDYSTS) = (uint16_t)~0x0001u;
  USB_REG16(REG_BRDYENB) &= (uint16_t)~0x0001u;
  configure_control_status();
}

static void handle_setup(void) {
  uint16_t request = USB_REG16(REG_USBREQ);
  uint16_t value = USB_REG16(REG_USBVAL);
  uint16_t index = USB_REG16(REG_USBINDX);
  uint16_t length = USB_REG16(REG_USBLENG);
  uint8_t request_type = (uint8_t)request;
  uint8_t request_code = (uint8_t)(request >> 8);

  last_request_type = request_type;
  last_request_code = request_code;
  last_request_value = value;
  if (request_type != 0x80u) {
    last_nonstandard_request_type = request_type;
    last_nonstandard_request_code = request_code;
    last_nonstandard_request_value = value;
    last_nonstandard_request_length = length;
    has_nonstandard_request = 1;
  }
  ++setup_count;
  debug_ep0_fifo_dtln = 0;
  debug_ep0_fifo_expected = 0;
  debug_ep0_bemp_seen = 0;
  debug_valid_before_buf = 0;
  debug_valid_after_clear = 0;
  display_dirty = 1;

  USB_REG16(REG_BRDYENB) &= (uint16_t)~0x0001u;
  USB_REG16(REG_BRDYSTS) = (uint16_t)~0x0001u;
  usb_clear_status(INTSTS0_VALID | INTSTS0_BRDY | INTSTS0_CTRT |
                   INTSTS0_BEMP);
  control_state = CTRL_IDLE;
  control_zlp_pending = 0;
  dcp_set_pid(DCPCTR_PID_NAK);

  if (request_type == 0x80 && request_code == 0x06) {
    configure_descriptor_reply(value, length);
    return;
  }

  if ((request_type & 0x60u) == 0x00u) {
    switch (request_code) {
      case 0x00: {
        static const uint8_t status[2] = {0, 0};
        start_control_in(status, sizeof status, length);
        if (!dcp_send_next_packet()) dcp_stall();
        return;
      }
      case 0x05:
        configure_control_status();
        return;
      case 0x08: {
        static uint8_t configuration_reply[1];
        configuration_reply[0] = current_configuration;
        start_control_in(configuration_reply, 1, length);
        if (!dcp_send_next_packet()) dcp_stall();
        return;
      }
      case 0x09:
        if (value == 1) {
          configure_bulk_pipes();
          current_configuration = 1;
          display_dirty = 1;
        } else if (value == 0) {
          USB_REG16(REG_PIPE1CTR) = PIPECTR_PID_NAK;
          USB_REG16(REG_PIPE2CTR) = PIPECTR_PID_NAK;
          configured = 0;
          current_configuration = 0;
          display_dirty = 1;
        } else {
          dcp_stall();
          return;
        }
        configure_control_status();
        return;
      case 0x0A: {
        static uint8_t alternate_reply[1];
        alternate_reply[0] = interface_alt;
        start_control_in(alternate_reply, 1, length);
        if (!dcp_send_next_packet()) dcp_stall();
        return;
      }
      case 0x0B:
        interface_alt = (uint8_t)value;
        configure_control_status();
        return;
      default:
        break;
    }
  }

  if (request_type == 0xA1 && request_code == 0x21 && value == 0u &&
      index == 0u && length == sizeof line_coding) {
    start_control_in(line_coding, sizeof line_coding, length);
    if (!dcp_send_next_packet()) dcp_stall();
    return;
  }

  if (request_type == 0x21 && request_code == 0x20 && value == 0u &&
      index == 0u && length == sizeof line_coding) {
    control_state = CTRL_OUT_DATA;
    USB_REG16(REG_DCPCFG) = 0;
    USB_REG16(REG_BRDYSTS) = (uint16_t)~0x0001u;
    USB_REG16(REG_BRDYENB) |= 0x0001u;
    if (!clear_setup_valid_before_buf()) {
      dcp_stall();
      return;
    }
    dcp_set_pid(DCPCTR_PID_BUF);
    return;
  }

  if (request_type == 0x21 && request_code == 0x22 && index == 0u &&
      length == 0u) {
    configure_control_status();
    return;
  }

  dcp_stall();
}

static void handle_control_complete(void) {
  if (control_state == CTRL_IN_DATA) {
    return;
  }

  if (control_state == CTRL_IN_STATUS) {
    control_state = CTRL_IDLE;
    return;
  }

  if (control_state == CTRL_OUT_DATA) {
    finish_line_coding_out();
  }
}

static void reset_tx_queue(void) {
  tx_head = 0;
  tx_tail = 0;
}

static uint8_t tx_queue_push(uint8_t byte) {
  uint16_t next = (uint16_t)((tx_head + 1u) & TX_QUEUE_MASK);
  if (next == tx_tail) return 0;
  tx_queue[tx_head] = byte;
  tx_head = next;
  return 1;
}

static uint16_t tx_queue_count(void) {
  return (uint16_t)((tx_head - tx_tail) & TX_QUEUE_MASK);
}

static void display_commit_line(void) {
  uint8_t row;
  for (row = 0; row + 1u < DISPLAY_LINES; ++row) {
    uint8_t column;
    for (column = 0; column < DISPLAY_LINE_SIZE; ++column) {
      display_lines[row][column] = display_lines[row + 1u][column];
    }
  }
  for (row = 0; row < DISPLAY_LINE_SIZE; ++row) {
    display_lines[DISPLAY_LINES - 1u][row] =
        row < current_line_length ? current_line[row] : '\0';
  }
  current_line_length = 0;
  current_line[0] = '\0';
  display_dirty = 1;
}

static void display_receive_byte(uint8_t byte) {
  if (byte == '\r') return;
  if (byte == '\n') {
    display_commit_line();
    return;
  }

  if (byte < 0x20u || byte > 0x7Eu) return;
  if (current_line_length + 1u >= DISPLAY_LINE_SIZE) {
    display_commit_line();
  }
  current_line[current_line_length++] = (char)byte;
  current_line[current_line_length] = '\0';
  display_dirty = 1;
}

static void usb_bulk_receive(void) {
  uint16_t available;
  uint16_t i;
  uint8_t packet[USB_MPS_BULK_HS];

  if (!select_fifo(1, 0)) return;
  available = USB_REG16(REG_CFIFOCTR) & CFIFOCTR_DTLN;
  if (available == 0) return;
  if (available > sizeof packet) available = sizeof packet;

  if (!fifo_read_bytes(packet, available)) {
    USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BCLR;
    return;
  }

  for (i = 0; i < available; ++i) {
    if (!tx_queue_push(packet[i])) {
      display_overflow = 1;
    }
    display_receive_byte(packet[i]);
  }
}

static void usb_bulk_transmit(void) {
  uint16_t count;
  uint16_t i;
  uint8_t packet[USB_MPS_BULK_HS];

  if (tx_head == tx_tail) return;

  /* 1. まず PIPE2 を選択して INBUFM (bit14 = 0x4000: 送信バッファにデータ残存) が 0 か確認 */
  if ((USB_REG16(REG_PIPE2CTR) & 0x4000u) != 0u) return;

  /* 2. CURPIPE と ISEL を安全に切り替える（一旦 CURPIPE=0 にしてから PIPE2 + ISEL=1 をセット） */
  USB_REG16(REG_CFIFOSEL) = CFIFOSEL_BIGEND | CFIFOSEL_MBW;
  USB_REG16(REG_CFIFOSEL) = 2u | CFIFOSEL_ISEL | CFIFOSEL_BIGEND | CFIFOSEL_MBW;
  if (!wait_fifo_ready()) return;

  count = tx_queue_count();
  if (count > bulk_mps) count = bulk_mps;
  for (i = 0; i < count; ++i) {
    packet[i] = tx_queue[tx_tail];
    tx_tail = (uint16_t)((tx_tail + 1u) & TX_QUEUE_MASK);
  }

  if (!fifo_write_bytes(packet, count)) {
    tx_tail = (uint16_t)((tx_tail - count) & TX_QUEUE_MASK);
    return;
  }

  /* 3. BVAL を立ててパケット確定し、PIPE2 の PID を BUF にしてホストからの IN トークンを待つ */
  USB_REG16(REG_CFIFOCTR) = CFIFOCTR_BVAL;
  USB_REG16(REG_PIPE2CTR) = PIPECTR_PID_BUF;
}

static void usb_poll(void) {
  uint16_t status = USB_REG16(REG_INTSTS0);
  uint16_t current_intsts0;
  uint16_t current_dvstctr0;

  if ((status & INTSTS0_VBINT) != 0) {
    usb_clear_status(INTSTS0_VBINT);
  }
  if ((status & INTSTS0_SOFR) != 0) {
    usb_clear_status(INTSTS0_SOFR);
  }

  status = USB_REG16(REG_INTSTS0);
  if ((status & INTSTS0_DVST) != 0) {
    usb_clear_status(INTSTS0_DVST);
    if ((status & 0x0070u) == 0x0010u) {
      ++bus_reset_count;
      configured = 0;
      current_configuration = 0;
      control_state = CTRL_IDLE;
      control_zlp_pending = 0;
      USB_REG16(REG_BRDYENB) &= (uint16_t)~0x0001u;
      USB_REG16(REG_BRDYSTS) = (uint16_t)~0x0001u;
      reset_tx_queue();
      USB_REG16(REG_DCPCTR) = DCPCTR_SQSET;
      USB_REG16(REG_PIPE1CTR) = PIPECTR_PID_NAK;
      USB_REG16(REG_PIPE2CTR) = PIPECTR_PID_NAK;
    }
    display_dirty = 1;
  }

  status = USB_REG16(REG_INTSTS0);
  if ((status & INTSTS0_VALID) != 0) {
    handle_setup();
  } else {
    if ((status & INTSTS0_BEMP) != 0) {
      uint16_t bemp_status = USB_REG16(REG_BEMPSTS);
      USB_REG16(REG_BEMPSTS) = (uint16_t)~0x0001u;
      usb_clear_status(INTSTS0_BEMP);
      if ((bemp_status & 0x0001u) != 0u) {
        debug_ep0_bemp_seen = 1;
        display_dirty = 1;
        if (control_state == CTRL_IN_DATA && !dcp_send_next_packet()) {
          dcp_stall();
        }
      }
    }

    status = USB_REG16(REG_INTSTS0);
    if ((status & INTSTS0_VALID) != 0) {
      handle_setup();
    } else {
      if ((status & INTSTS0_BRDY) != 0) {
        uint16_t brdy_status = USB_REG16(REG_BRDYSTS);
        if ((brdy_status & 0x0001u) != 0u) {
          USB_REG16(REG_BRDYSTS) = (uint16_t)~0x0001u;
          if (control_state == CTRL_OUT_DATA) finish_line_coding_out();
        }
        usb_clear_status(INTSTS0_BRDY);
      }

      status = USB_REG16(REG_INTSTS0);
      if ((status & INTSTS0_VALID) != 0) {
        handle_setup();
      } else if ((status & INTSTS0_CTRT) != 0) {
        usb_clear_status(INTSTS0_CTRT);
        handle_control_complete();
      }
    }
  }

  if (configured) {
    usb_bulk_receive();
    usb_bulk_transmit();
  }

  current_intsts0 = USB_REG16(REG_INTSTS0);
  current_dvstctr0 = USB_REG16(REG_DVSTCTR0);
  if (current_intsts0 != debug_intsts0 ||
      current_dvstctr0 != debug_dvstctr0) {
    display_dirty = 1;
  }
  debug_intsts0 = current_intsts0;
  debug_dvstctr0 = current_dvstctr0;
}

static void set_register_snapshot(struct init_register_snapshot *snapshot,
                                  const char *name, uint32_t address,
                                  uint32_t value, uint8_t width) {
  snapshot->name = name;
  snapshot->address = address;
  snapshot->value = value;
  snapshot->width = width;
}

static void snapshot_register(uint8_t index, const char *name,
                              uint32_t address, uint32_t value,
                              uint8_t width) {
  set_register_snapshot(&usb_init_diagnostic.registers[index], name,
                        address, value, width);
}

static void capture_preinit_dump(void) {
  static const uint32_t gpio_addresses[] = {
      0xA4050180UL, 0xA4050182UL, 0xA40501D0UL, 0xA40501D2UL,
      0xA40501D4UL, 0xA40501D6UL, 0xA40501D8UL, 0xA40501DAUL,
      0xA40501DCUL};
  static const char *const gpio_names[] = {
      "PINSEL_L", "PINSEL_H", "GPIO_D0", "GPIO_D2", "USB_DATA",
      "GPIO_D6", "GPIO_D8", "GPIO_DA", "GPIO_DC"};
  uint8_t index;

  for (index = 0; index < PREINIT_USBF_REG_COUNT; ++index) {
    uint32_t offset = (uint32_t)index * 2u;
    if (offset == REG_CFIFO) {
      /* Reading CFIFO can consume data, so preserve the pre-init FIFO state. */
      set_register_snapshot(&preinit_usbf[index], "CFIFO", USBF_BASE + offset,
                            0, 0);
    } else {
      set_register_snapshot(&preinit_usbf[index], "USBF",
                            USBF_BASE + offset, USB_REG16(offset), 16);
    }
  }

  set_register_snapshot(&preinit_phy[0], "USB_PHY_10", 0xA4080010UL,
                        MMIO16(0xA4080010UL), 16);
  set_register_snapshot(&preinit_phy[1], "USB_PHY_14", 0xA4080014UL,
                        MMIO16(0xA4080014UL), 16);
  set_register_snapshot(&preinit_phy[2], "USB_PHY_94", 0xA4080094UL,
                        MMIO8(0xA4080094UL), 8);
  set_register_snapshot(&preinit_phy[3], "USB_PHY_A4", 0xA40800A4UL,
                        MMIO8(0xA40800A4UL), 8);

  for (index = 0; index < 9u; ++index) {
    set_register_snapshot(&preinit_gpio[index], gpio_names[index],
                          gpio_addresses[index],
                          MMIO16(gpio_addresses[index]), 16);
  }
  set_register_snapshot(&preinit_gpio[9], "USBCLKCR", CPG_USBCLKCR_ADDR,
                        MMIO32(CPG_USBCLKCR_ADDR), 32);
  set_register_snapshot(&preinit_gpio[10], "MSTPCR2", CPG_MSTPCR2_ADDR,
                        MMIO32(CPG_MSTPCR2_ADDR), 32);
}

static void record_usb_init_failure(uint8_t step) {
  usb_init_diagnostic.step = step;

  snapshot_register(0, "SYSCFG0", USBF_BASE + REG_SYSCFG0,
                    USB_REG16(REG_SYSCFG0), 16);
  snapshot_register(1, "DVSTCTR0", USBF_BASE + REG_DVSTCTR0,
                    USB_REG16(REG_DVSTCTR0), 16);
  snapshot_register(2, "CFIFOSEL", USBF_BASE + REG_CFIFOSEL,
                    USB_REG16(REG_CFIFOSEL), 16);
  snapshot_register(3, "CFIFOCTR", USBF_BASE + REG_CFIFOCTR,
                    USB_REG16(REG_CFIFOCTR), 16);
  snapshot_register(4, "DCPCTR", USBF_BASE + REG_DCPCTR,
                    USB_REG16(REG_DCPCTR), 16);
  snapshot_register(5, "DCPMAXP", USBF_BASE + REG_DCPMAXP,
                    USB_REG16(REG_DCPMAXP), 16);
  snapshot_register(6, "MSTPCR2", CPG_MSTPCR2_ADDR,
                    MMIO32(CPG_MSTPCR2_ADDR), 32);
  snapshot_register(7, "USBCLKCR", CPG_USBCLKCR_ADDR,
                    MMIO32(CPG_USBCLKCR_ADDR), 32);
  snapshot_register(8, "R64CNT", 0xA413FEC0UL,
                    MMIO8(0xA413FEC0UL), 8);
  snapshot_register(9, "USB_PHY_A4", 0xA40800A4UL,
                    MMIO8(0xA40800A4UL), 8);
  snapshot_register(10, "USB_PHY_94", 0xA4080094UL,
                    MMIO8(0xA4080094UL), 8);
  snapshot_register(11, "USB_PHY_14", 0xA4080014UL,
                    MMIO16(0xA4080014UL), 16);
  snapshot_register(12, "USB_PHY_10", 0xA4080010UL,
                    MMIO16(0xA4080010UL), 16);
  snapshot_register(13, "PINSEL_H", 0xA4050182UL,
                    MMIO16(0xA4050182UL), 16);
  snapshot_register(14, "PINSEL_L", 0xA4050180UL,
                    MMIO16(0xA4050180UL), 16);
  if (step == USB_INIT_STEP_DP5_PORT_CHECK) {
    snapshot_register(15, "USB_MODE", 0xA4050162UL,
                      MMIO8(0xA4050162UL), 8);
  } else if (step == USB_INIT_STEP_NOR_TIMER_WAIT) {
    snapshot_register(15, "NOR_TIMER", NOR_TIMER_ADDR,
                      MMIO32(NOR_TIMER_ADDR), 32);
  } else {
    snapshot_register(15, "USB_DATA", 0xA40501D4UL,
                      MMIO16(0xA40501D4UL), 16);
  }
}

static char hex_digit(uint8_t value) {
  value &= 0x0Fu;
  return value < 10u ? (char)('0' + value) : (char)('A' + value - 10u);
}

static void draw_snapshot_line(uint16_t x, uint16_t y,
                               const struct init_register_snapshot *snapshot) {
  char line[48];
  uint8_t position = 0;
  int8_t shift;
  uint8_t i;

  line[position++] = '0';
  line[position++] = 'x';
  for (shift = 28; shift >= 0; shift -= 4) {
    line[position++] = hex_digit((uint8_t)(snapshot->address >> shift));
  }
  line[position++] = ' ';
  for (i = 0; snapshot->name[i] != '\0'; ++i) {
    line[position++] = snapshot->name[i];
  }
  line[position++] = '=';
  if (snapshot->width == 0u) {
    line[position++] = '<';
    line[position++] = 'F';
    line[position++] = 'I';
    line[position++] = 'F';
    line[position++] = 'O';
    line[position++] = '>';
  } else {
    line[position++] = '0';
    line[position++] = 'x';
    for (shift = (int8_t)(snapshot->width - 4u); shift >= 0; shift -= 4) {
      line[position++] = hex_digit((uint8_t)(snapshot->value >> shift));
    }
  }
  line[position] = '\0';
  render_text(x, y, line);
}

static void draw_preinit_dump_page(struct font *font, uint8_t page,
                                   uint8_t init_mode) {
  uint16_t line_height = font->height == 0 ? 16u : font->height;
  uint16_t y = (uint16_t)(4u + line_height * 3u);
  uint8_t index;

  set_pen(create_rgb16(0, 0, 0));
  draw_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
  set_pen(create_rgb16(255, 255, 255));
  render_text(8, 4, "DP5 PRE-INIT REGISTER DUMP");
  set_pen(create_rgb16(180, 220, 255));
  render_text(8, (uint16_t)(4u + line_height),
              init_mode == USB_INIT_MODE_PRESERVE_OS
                  ? "Init mode: PRESERVE OS settings"
                  : "Init mode: NORMAL initialization");

  if (page < 2u) {
    uint8_t first_index = page == 0u ? 0u : 26u;
    uint8_t page_count = page == 0u ? 26u : 25u;
    uint8_t left_count = (uint8_t)((page_count + 1u) / 2u);

    render_text(8, (uint16_t)(4u + line_height * 2u),
                page == 0u ? "USBF +00..+32 (16-bit), page 1/2"
                           : "USBF +34..+64 (16-bit), page 2/2");
    for (index = 0; index < left_count; ++index) {
      uint8_t left_index = (uint8_t)(first_index + index);
      uint8_t right_index = (uint8_t)(first_index + left_count + index);
      draw_snapshot_line(8, y, &preinit_usbf[left_index]);
      if (right_index < (uint8_t)(first_index + page_count)) {
        draw_snapshot_line(270, y, &preinit_usbf[right_index]);
      }
      y = (uint16_t)(y + line_height);
    }
  } else if (page == 2u) {
    render_text(8, (uint16_t)(4u + line_height * 2u),
                "USB PHY: initialized offsets");
    for (index = 0; index < PREINIT_PHY_REG_COUNT; ++index) {
      draw_snapshot_line(8, y, &preinit_phy[index]);
      y = (uint16_t)(y + line_height);
    }
  } else {
    render_text(8, (uint16_t)(4u + line_height * 2u),
                "GPIO + CPG: pre-init values");
    for (index = 0; index < PREINIT_GPIO_REG_COUNT; ++index) {
      draw_snapshot_line(8, y, &preinit_gpio[index]);
      y = (uint16_t)(y + line_height);
    }
  }

  set_pen(create_rgb16(255, 190, 100));
  render_text(8, (uint16_t)(SCREEN_HEIGHT - line_height * 2u),
              "UP/DOWN/ENTER: page  LEFT/RIGHT: mode");
  render_text(8, (uint16_t)(SCREEN_HEIGHT - line_height),
              "F1: start  POWER/BACK: exit");
  lcdc_copy_vram();
}

static uint8_t preinit_dump_menu(struct font *font, uint8_t *init_mode) {
  uint8_t page = 0;
  uint8_t redraw = 1;

  *init_mode = USB_INIT_MODE_NORMAL;
  while (1) {
    if (redraw) {
      draw_preinit_dump_page(font, page, *init_mode);
      redraw = 0;
    }

    keypad_read();
    if (get_key_state(KEY_POWER) || get_key_state(KEY_BACK)) return 0;

    if (get_key_pressed(KEY_UP) || get_key_pressed(KEY_PAGE_UP)) {
      page = (uint8_t)((page + PREINIT_PAGE_COUNT - 1u) %
                       PREINIT_PAGE_COUNT);
      redraw = 1;
    }
    if (get_key_pressed(KEY_DOWN) || get_key_pressed(KEY_PAGE_DOWN) ||
        get_key_pressed(KEY_ENTER)) {
      page = (uint8_t)((page + 1u) % PREINIT_PAGE_COUNT);
      redraw = 1;
    }
    if (get_key_pressed(KEY_LEFT) || get_key_pressed(KEY_RIGHT)) {
      *init_mode = *init_mode == USB_INIT_MODE_NORMAL
                       ? USB_INIT_MODE_PRESERVE_OS
                       : USB_INIT_MODE_NORMAL;
      redraw = 1;
    }
    if (get_key_pressed(KEY_FUNC_1)) return 1;
  }
}

static void append_hex32(char *buffer, uint8_t *position, uint32_t value) {
  int8_t shift;

  for (shift = 28; shift >= 0; shift -= 4) {
    buffer[(*position)++] = hex_digit((uint8_t)(value >> shift));
  }
}

static void append_text(char *buffer, uint8_t *position, const char *text) {
  while (*text != '\0') buffer[(*position)++] = *text++;
}

static void append_hex8(char *buffer, uint8_t *position, uint8_t value) {
  buffer[(*position)++] = hex_digit((uint8_t)(value >> 4));
  buffer[(*position)++] = hex_digit(value);
}

static void append_hex16(char *buffer, uint8_t *position, uint16_t value) {
  int8_t shift;

  for (shift = 12; shift >= 0; shift -= 4) {
    buffer[(*position)++] = hex_digit((uint8_t)(value >> shift));
  }
}

static void draw_cpg_dump_line(uint16_t x, uint16_t y, uint8_t first_index) {
  char line[48];
  uint8_t position = 0;
  uint8_t index;

  for (index = first_index;
       index < CPG_DUMP_WORDS && index < (uint8_t)(first_index + 2u);
       ++index) {
    uint8_t offset = (uint8_t)(index * 4u);

    if (index != first_index) line[position++] = ' ';
    line[position++] = '+';
    line[position++] = hex_digit((uint8_t)(offset >> 4));
    line[position++] = hex_digit(offset);
    line[position++] = '=';
    append_hex32(line, &position, cpg_before[index]);
    line[position++] = '>';
    append_hex32(line, &position, cpg_after[index]);
  }
  line[position] = '\0';
  render_text(x, y, line);
}

static char *usb_init_step_name(uint8_t step) {
  switch (step) {
    case USB_INIT_STEP_CLOCK_GATES:
      return "CPG/PHY clock setup readback mismatch";
    case USB_INIT_STEP_PIN_SELECTION:
      return "USB pin selection readback mismatch";
    case USB_INIT_STEP_PHY_CLOCK_WAIT:
      return "PHY clock did not toggle 14 times";
    case USB_INIT_STEP_USBF_SCKE:
      return "USBF SCKE readback failed";
    case USB_INIT_STEP_USBF_CORE_ENABLE:
      return "USBF core-enable readback failed";
    case USB_INIT_STEP_DCP_FIFO_SELECT:
      return "DCP CFIFO select/FRDY timeout";
    case USB_INIT_STEP_DCP_FIFO_READY:
      return "DCP CFIFO FRDY after BCLR timeout";
    case USB_INIT_STEP_NOR_TIMER_WAIT:
      return "NOR-compatible timer wait timed out";
    case USB_INIT_STEP_DP5_PORT_CHECK:
      return "DP5 USB mode input was not ready";
    default:
      return "Unknown USB initialization failure";
  }
}

static void draw_usb_init_error(struct font *font, uint8_t cpg_dump_page) {
  char step_line[64] = "Step ";
  uint8_t position = 5;
  uint8_t step = usb_init_diagnostic.step;
  char *description = usb_init_step_name(step);
  uint16_t line_height = font->height == 0 ? 16u : font->height;
  uint16_t y;
  uint8_t i;

  if (step >= 10u) step_line[position++] = (char)('0' + step / 10u);
  step_line[position++] = (char)('0' + step % 10u);
  step_line[position++] = ':';
  step_line[position++] = ' ';
  while (*description != '\0') step_line[position++] = *description++;
  step_line[position] = '\0';

  set_pen(create_rgb16(0, 0, 0));
  draw_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
  set_pen(create_rgb16(255, 80, 80));
  render_text(8, 4, "USB initialization failed");
  set_pen(create_rgb16(255, 220, 100));
  render_text(8, (uint16_t)(4u + line_height), step_line);

  set_pen(create_rgb16(220, 230, 255));
  y = (uint16_t)(4u + line_height * 2u);
  if (cpg_dump_page) {
    render_text(8, y, "CPG +00..+60: before>after");
    y = (uint16_t)(y + line_height);
    for (i = 0; i < CPG_DUMP_WORDS; i = (uint8_t)(i + 2u)) {
      draw_cpg_dump_line(8, y, i);
      y = (uint16_t)(y + line_height);
    }
  } else {
    for (i = 0; i < 16u && y + line_height < SCREEN_HEIGHT - line_height; ++i) {
      draw_snapshot_line(8, y, &usb_init_diagnostic.registers[i]);
      y = (uint16_t)(y + line_height);
    }
  }

  set_pen(create_rgb16(255, 190, 100));
  render_text(8, (uint16_t)(SCREEN_HEIGHT - line_height),
              cpg_dump_page
                  ? "ENTER: USB registers  POWER/BACK: exit"
                  : "ENTER: CPG dump  POWER/BACK: exit");
  lcdc_copy_vram();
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

  USB_REG16(REG_SYSCFG0) |= SYSCFG0_DPRPU;
  if (!wait_nor_timer_units(1u)) {
    record_usb_init_failure(USB_INIT_STEP_NOR_TIMER_WAIT);
    return 0;
  }
  USB_REG16(REG_DVSTCTR0) = 0;
  USB_REG16(REG_INTENB0) = 0;
  USB_REG16(REG_BRDYENB) = 0;
  USB_REG16(REG_NRDYENB) = 0;
  USB_REG16(REG_BEMPENB) = 0;
  usb_clear_status(INTSTS0_VBINT | INTSTS0_SOFR | INTSTS0_DVST |
                   INTSTS0_CTRT | INTSTS0_BEMP | INTSTS0_VALID);
  USB_REG16(REG_INTENB0) = 0x9D00u;
  USB_REG16(REG_BEMPENB) = 0x0001u;
  return 1;
}

static uint8_t usb_init(uint8_t preserve_os_state) {
  if (!usb_board_init_dp5(preserve_os_state)) return 0;
  if (!preserve_os_state && !usb_controller_init()) return 0;

  if (preserve_os_state) {
    USB_REG16(REG_SYSCFG0) |= SYSCFG0_DPRPU;
    MMIO16(0xA40501D4UL) |= 0x0600u;
  }
  return 1;
}

static void usb_disconnect_dp5(uint8_t preserve_os_state) {
  uint32_t saved_sr = usb_irq_save_and_disable();

  if (preserve_os_state) {
    USB_REG16(REG_SYSCFG0) = (uint16_t)preinit_usbf[0].value;
    MMIO16(0xA40501D4UL) = (uint16_t)preinit_gpio[4].value;
  } else {
    MMIO8(0xA40800A4UL) = 0x02u;
    MMIO8(0xA4080094UL) = 0x30u;
    MMIO16(0xA4080014UL) &= 0xFF0Fu;
    MMIO16(0xA4080010UL) &= 0x0FFFu;
    USB_REG16(REG_SYSCFG0) &= (uint16_t)~SYSCFG0_DPRPU;
    USB_REG16(REG_SYSCFG0) &= (uint16_t)~SYSCFG0_USBE;
    (void)wait_nor_timer_units(10u);
    USB_REG16(REG_SYSCFG0) = 0;
    MMIO16(0xA40501D4UL) = 0;
    MMIO32(CPG_MSTPCR2_ADDR) |= CPG_MSTPCR2_USB_STOP;
    MMIO32(CPG_USBCLKCR_ADDR) |= CPG_USBCLKCR_USB_STOP;
    MMIO16(0xA4050182UL) |= 0xC000u;
    MMIO16(0xA4050180UL) =
        (uint16_t)((MMIO16(0xA4050180UL) & 0xFF3Fu) | 0x0040u);
  }
  usb_irq_restore(saved_sr);
}

static void draw_screen(struct font *font) {
  char debug_line[64];
  uint16_t line_height;
  uint16_t y;
  uint8_t position;
  uint8_t i;

  if (!display_dirty) return;
  display_dirty = 0;

  line_height = font->height == 0 ? 16u : font->height;
  set_pen(create_rgb16(0, 0, 0));
  draw_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

  set_pen(create_rgb16(255, 255, 255));
  render_text(8, 6, "XD-A3800 USB CDC echo");

  if (configured) {
    set_pen(create_rgb16(0, 255, 0));
    render_text(8, (uint16_t)(8u + line_height * 2u), "USB: connected");
  } else {
    set_pen(create_rgb16(255, 200, 0));
    render_text(8, (uint16_t)(8u + line_height * 2u), "USB: waiting for PC");
  }

  position = 0;
  append_text(debug_line, &position, "RST#=");
  append_hex32(debug_line, &position, bus_reset_count);
  append_text(debug_line, &position, " DVSQ=");
  debug_line[position++] = hex_digit((uint8_t)((debug_intsts0 >> 4) & 0x07u));
  append_text(debug_line, &position, " SETUP#=");
  append_hex32(debug_line, &position, setup_count);
  debug_line[position] = '\0';
  set_pen(create_rgb16(180, 220, 255));
  render_text(8, (uint16_t)(8u + line_height * 3u), debug_line);

  position = 0;
  append_text(debug_line, &position, "REQ=");
  append_hex8(debug_line, &position, last_request_type);
  debug_line[position++] = '/';
  append_hex8(debug_line, &position, last_request_code);
  append_text(debug_line, &position, " VAL=");
  append_hex16(debug_line, &position, last_request_value);
  append_text(debug_line, &position, " INTSTS0=");
  append_hex16(debug_line, &position, debug_intsts0);
  append_text(debug_line, &position, " DVSTCTR0=");
  append_hex16(debug_line, &position, debug_dvstctr0);
  debug_line[position] = '\0';
  render_text(8, (uint16_t)(8u + line_height * 4u), debug_line);

  position = 0;
  append_text(debug_line, &position, "NS=");
  if (has_nonstandard_request) {
    append_hex8(debug_line, &position, last_nonstandard_request_type);
    debug_line[position++] = '/';
    append_hex8(debug_line, &position, last_nonstandard_request_code);
    append_text(debug_line, &position, " VAL=");
    append_hex16(debug_line, &position, last_nonstandard_request_value);
    append_text(debug_line, &position, " LEN=");
    append_hex16(debug_line, &position, last_nonstandard_request_length);
  } else {
    append_text(debug_line, &position, "none");
  }
  debug_line[position] = '\0';
  render_text(8, (uint16_t)(8u + line_height * 5u), debug_line);

  position = 0;
  append_text(debug_line, &position, "EP0 DTLN=");
  append_hex16(debug_line, &position, debug_ep0_fifo_dtln);
  append_text(debug_line, &position, " EXP=");
  append_hex16(debug_line, &position, debug_ep0_fifo_expected);
  append_text(debug_line, &position, " BEMP=");
  debug_line[position++] = debug_ep0_bemp_seen ? '1' : '0';
  append_text(debug_line, &position, " VALID=");
  debug_line[position++] = debug_valid_before_buf ? '1' : '0';
  debug_line[position++] = '/';
  debug_line[position++] = debug_valid_after_clear ? '1' : '0';
  debug_line[position] = '\0';
  render_text(8, (uint16_t)(8u + line_height * 6u), debug_line);

  set_pen(create_rgb16(180, 220, 255));
  render_text(8, (uint16_t)(8u + line_height * 7u),
              "Received text (echoed to PC):");

  set_pen(create_rgb16(255, 255, 255));
  y = (uint16_t)(8u + line_height * 9u);
  for (i = 0; i < DISPLAY_LINES; ++i) {
    if (y + line_height >= SCREEN_HEIGHT - line_height) break;
    if (display_lines[i][0] != '\0') {
      render_text(8, y, display_lines[i]);
    }
    y = (uint16_t)(y + line_height);
  }
  if (current_line[0] != '\0' &&
      y + line_height < SCREEN_HEIGHT - line_height) {
    render_text(8, y, current_line);
  }

  if (display_overflow) {
    set_pen(create_rgb16(255, 80, 80));
    render_text(8, SCREEN_HEIGHT - line_height, "Warning: echo queue full");
  } else {
    set_pen(create_rgb16(120, 120, 120));
    render_text(8, SCREEN_HEIGHT - line_height, "Press POWER or BACK to exit");
  }

  lcdc_copy_vram();
}

int main(void *ptr) {
  struct font *font;
  uint32_t saved_sr;
  uint8_t init_mode;

  if (*(long *)ptr == 1) return -1;

  font = get_font();
  if (font == 0) return -2;

  /* Freeze OS USB handling before taking the register snapshot. */
  saved_sr = usb_irq_save_and_disable();
  capture_preinit_dump();
  if (!preinit_dump_menu(font, &init_mode)) {
    usb_irq_restore(saved_sr);
    return -2;
  }

  if (!usb_init(init_mode)) {
    uint8_t cpg_dump_page = 0;

    usb_irq_restore(saved_sr);
    draw_usb_init_error(font, cpg_dump_page);
    while (1) {
      keypad_read();
      if (get_key_state(KEY_POWER) || get_key_state(KEY_BACK)) {
        usb_disconnect_dp5(init_mode);
        return -4;
      }
      if (get_key_pressed(KEY_ENTER)) {
        cpg_dump_page ^= 1u;
        draw_usb_init_error(font, cpg_dump_page);
      }
    }
  }

  display_dirty = 1;
  while (1) {
    usb_poll();
    keypad_read();
    draw_screen(font);
    if (get_key_state(KEY_POWER) || get_key_state(KEY_BACK)) {
      usb_disconnect_dp5(init_mode);
      usb_irq_restore(saved_sr);
      return -2;
    }
  }
}
