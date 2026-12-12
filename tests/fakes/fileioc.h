/* Test double for just the CEdev FileIOC calls used in save.c. This
   directory is never added to the calculator compiler's search path. */
#ifndef FAKE_FILEIOC_H
#define FAKE_FILEIOC_H

#include <stddef.h>
#include <stdint.h>

uint8_t ti_Open(const char *name, const char *mode);
int ti_Close(uint8_t handle);
uint16_t ti_GetSize(uint8_t handle);
size_t ti_Read(void *dest, size_t size, size_t count, uint8_t handle);
size_t ti_Write(const void *src, size_t size, size_t count, uint8_t handle);
size_t os_MemChk(void **free_start);
#define OS_TYPE_APPVAR (0x15)
int os_ChkFindSym(uint8_t type, const char *name, void **entry, void **data);

#endif
