/* Custom linker script for Algo_Demo */
/* This script ensures .sec_algo_fw_* sections are sorted by name and removes padding */

SECTIONS
{
  /* Insert after .data section and sort .sec_algo_fw_* sections by name */
  .sec_algo_fw_sections : {
    *(SORT_BY_NAME(.sec_algo_fw_*))
  }
  
  /* Command function section */
  .cmdcall_func : {
    __start_cmdcall_func = .;
    *(.cmdcall_func)
    __stop_cmdcall_func = .;
  }
  
  /* Command name section */
  .cmdcall_name : {
    *(.cmdcall_name)
  }
  
  /* Command description section */
  .cmdcall_desc : {
    *(.cmdcall_desc)
  }
}

INSERT AFTER .data;
