/* Custom linker script for Algo_Demo */
/* This script ensures .sec_algo_fw_* sections are sorted by name and removes padding */

SECTIONS
{
  /* Insert after .data section and sort .sec_algo_fw_* sections by name */
  .sec_algo_fw_sections : {
    *(SORT_BY_NAME(.sec_algo_fw_*))
  }
}

INSERT AFTER .data;
