#include "gd30ad3344.h"

#define GD30AD3344_CFG_OS_SINGLE        0x8000U
#define GD30AD3344_CFG_MUX_AIN0_GND     0x4000U
#define GD30AD3344_CFG_PGA_4_096V       0x0200U
#define GD30AD3344_CFG_MODE_SINGLE      0x0100U
#define GD30AD3344_CFG_DR_100SPS        0x0080U
#define GD30AD3344_CFG_PULLUP_EN        0x0008U
#define GD30AD3344_CFG_NOP_UPDATE       0x0002U
#define GD30AD3344_CFG_RESERVED         0x0001U

#define GD30AD3344_AIN0_CONFIG          (GD30AD3344_CFG_OS_SINGLE | \
                                         GD30AD3344_CFG_MUX_AIN0_GND | \
                                         GD30AD3344_CFG_PGA_4_096V | \
                                         GD30AD3344_CFG_MODE_SINGLE | \
                                         GD30AD3344_CFG_DR_100SPS | \
                                         GD30AD3344_CFG_PULLUP_EN | \
                                         GD30AD3344_CFG_NOP_UPDATE | \
                                         GD30AD3344_CFG_RESERVED)

void GD30AD3344_GPIO_Init(void)
{
  rcu_periph_clock_enable(GD30AD3344_GPIO_RCU);

  gpio_af_set(GD30AD3344_GPIO_PORT, GPIO_AF_5,
              GD30AD3344_SCK_PIN | GD30AD3344_MISO_PIN | GD30AD3344_MOSI_PIN);
  gpio_mode_set(GD30AD3344_GPIO_PORT, GPIO_MODE_AF, GPIO_PUPD_NONE,
                GD30AD3344_SCK_PIN | GD30AD3344_MISO_PIN | GD30AD3344_MOSI_PIN);
  gpio_output_options_set(GD30AD3344_GPIO_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_25MHZ,
                          GD30AD3344_SCK_PIN | GD30AD3344_MISO_PIN | GD30AD3344_MOSI_PIN);

  gpio_mode_set(GD30AD3344_GPIO_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE,
                GD30AD3344_CS_PIN | GD30AD3344_FLASH_CS_PIN);
  gpio_output_options_set(GD30AD3344_GPIO_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ,
                          GD30AD3344_CS_PIN | GD30AD3344_FLASH_CS_PIN);

  GD30AD3344_CS_High();
  gpio_bit_set(GD30AD3344_FLASH_CS_PORT, GD30AD3344_FLASH_CS_PIN);
}

void GD30AD3344_SPI_Init(void)
{
  spi_parameter_struct spi_init_struct;

  rcu_periph_clock_enable(GD30AD3344_SPI_RCU);
  spi_i2s_deinit(GD30AD3344_SPI);

  spi_init_struct.trans_mode           = SPI_TRANSMODE_FULLDUPLEX;
  spi_init_struct.device_mode          = SPI_MASTER;
  spi_init_struct.frame_size           = SPI_FRAMESIZE_16BIT;
  spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_2EDGE;
  spi_init_struct.nss                  = SPI_NSS_SOFT;
  spi_init_struct.prescale             = SPI_PSC_128;
  spi_init_struct.endian               = SPI_ENDIAN_MSB;
  spi_init(GD30AD3344_SPI, &spi_init_struct);
  spi_enable(GD30AD3344_SPI);
}

void GD30AD3344_CS_Low(void)
{
  gpio_bit_reset(GD30AD3344_GPIO_PORT, GD30AD3344_CS_PIN);
}

void GD30AD3344_CS_High(void)
{
  gpio_bit_set(GD30AD3344_GPIO_PORT, GD30AD3344_CS_PIN);
}

static void GD30AD3344_Select(void)
{
  gpio_bit_set(GD30AD3344_FLASH_CS_PORT, GD30AD3344_FLASH_CS_PIN);
  GD30AD3344_SPI_Init();
  GD30AD3344_CS_Low();
}

uint16_t GD30AD3344_SPI_TxRx16(uint16_t tx_data)
{
  while (RESET == spi_i2s_flag_get(GD30AD3344_SPI, SPI_FLAG_TBE));
  spi_i2s_data_transmit(GD30AD3344_SPI, tx_data);
  while (RESET == spi_i2s_flag_get(GD30AD3344_SPI, SPI_FLAG_RBNE));
  return spi_i2s_data_receive(GD30AD3344_SPI);
}

void GD30AD3344_Init(void)
{
  GD30AD3344_GPIO_Init();
  GD30AD3344_SPI_Init();
  gpio_bit_set(GD30AD3344_FLASH_CS_PORT, GD30AD3344_FLASH_CS_PIN);
  GD30AD3344_CS_High();
  (void)GD30AD3344_ReadRaw_AIN0();
}

int16_t GD30AD3344_ReadRaw_AIN0(void)
{
  uint16_t rx_data;

  gpio_bit_set(GD30AD3344_FLASH_CS_PORT, GD30AD3344_FLASH_CS_PIN);

  GD30AD3344_Select();
  (void)GD30AD3344_SPI_TxRx16(GD30AD3344_AIN0_CONFIG);
  GD30AD3344_CS_High();

  delay_1ms(GD30AD3344_CONVERSION_DELAY_MS);

  GD30AD3344_Select();
  rx_data = GD30AD3344_SPI_TxRx16(GD30AD3344_AIN0_CONFIG);
  GD30AD3344_CS_High();

  return (int16_t)rx_data;
}

float GD30AD3344_RawToVoltage(int16_t raw)
{
  return ((float)raw * GD30AD3344_FSR_VOLTAGE) / 32768.0f;
}
