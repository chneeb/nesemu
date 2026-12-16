/* Corn 2020
**
** ESP-IDF entry point (was nesemu.ino). Mounts the SD card (or SPIFFS),
** starts the controller, then runs the ROM menu and the emulator.
**
** Permission to use, copy, modify, and/or distribute this software for
** any purpose with or without fee is hereby granted, provided that the
** above copyright notice and this permission notice appear in all copies.
**
** THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL
** WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED
** WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR
** BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES
** OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
** WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
** ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
** SOFTWARE.
*/

#include <stdio.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_err.h"
#include "esp_vfs_fat.h"
#include "esp_spiffs.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "driver/gpio.h"
#include "sdmmc_cmd.h"

#include "config.h"
#include "Controller.h"
#include "nofrendo.h"
#include "menu.h"

#ifdef SKIP_MENU
char *selectedRomFilename = "/spiffs/unknown.nes";
#else
extern char *selectedRomFilename;
#endif

#ifdef CONFIG_SD_CARD
static esp_err_t registerSdCard(void)
{
  // The LCD owns VSPI (SPI3); the SD card gets HSPI (SPI2).
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = SPI2_HOST;
  // IDF 5 re-reads the SCR at full speed to verify the link; 20 MHz over
  // fly leads fails that with a CRC error. ROMs are copied to flash once,
  // so a slower card clock costs little.
  host.max_freq_khz = CONFIG_SD_FREQ_KHZ;

  spi_bus_config_t bus_cfg = {
    .mosi_io_num = CONFIG_SD_MOSI,
    .miso_io_num = CONFIG_SD_MISO,
    .sclk_io_num = CONFIG_SD_SCK,
    .quadwp_io_num = -1,
    .quadhd_io_num = -1,
    .max_transfer_sz = 4000,
  };
  // SD cards in SPI mode need pull-ups on the data lines
  gpio_set_pull_mode(CONFIG_SD_MISO, GPIO_PULLUP_ONLY);
  gpio_set_pull_mode(CONFIG_SD_MOSI, GPIO_PULLUP_ONLY);
  gpio_set_pull_mode(CONFIG_SD_CS, GPIO_PULLUP_ONLY);

  esp_err_t ret = spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH2); // the LCD bus takes channel 1
  if (ret != ESP_OK) return ret;

  sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot_config.gpio_cs = CONFIG_SD_CS;
  slot_config.host_id = SPI2_HOST;

  esp_vfs_fat_sdmmc_mount_config_t mount_config = {
    .format_if_mount_failed = false,
    .max_files = 2,
    .allocation_unit_size = 16 * 1024,
  };

  sdmmc_card_t *card;
  ret = esp_vfs_fat_sdspi_mount("/spiffs", &host, &slot_config, &mount_config, &card);
  if (ret == ESP_OK) sdmmc_card_print_info(stdout, card);
  return ret;
}
#else
static esp_err_t registerSpiffs(void)
{
  esp_vfs_spiffs_conf_t conf = {
    .base_path = "/spiffs",
    .partition_label = NULL,
    .max_files = 5,
    .format_if_mount_failed = false
  };

  esp_err_t ret = esp_vfs_spiffs_register(&conf);

  struct stat st;
  if (stat(ROM_LIST, &st) != 0)
    printf("Cannot locate rom list in %s", ROM_LIST);
  return ret;
}
#endif

void esp_wake_deep_sleep(void)
{
  esp_restart();
}

void app_main(void)
{
#ifdef CONFIG_SD_CARD
  vTaskDelay(pdMS_TO_TICKS(300)); // let the SD card power up
  if (registerSdCard() != ESP_OK) {
    printf("Failed to mount SD card\n");
    while (1) vTaskDelay(1);
  }
#else
  if (registerSpiffs() != ESP_OK) {
    printf("Failed to mount SPIFFS partition\n");
    while (1) vTaskDelay(1);
  }
#endif

  ControllerInit();

#ifndef SKIP_MENU
  selectedRomFilename = runMenu();
#endif

  printf("NoFrendo start!\n");
  nofrendo_main(0, NULL);
  printf("Ops...NoFrendo died?!\n");
  while (1) vTaskDelay(1);
}
