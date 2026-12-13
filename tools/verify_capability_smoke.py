#!/usr/bin/env python3
import os
import shutil
import socket
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORK = ROOT / "build" / "capability_smoke"
SERIAL_PORTS = {
    "8bit": 45556,
    "16bit": 45557,
    "32bit": 45558,
    "64bit": 45559,
    "default": 45560,
}
LIMINE_DIR = Path(os.environ.get(
    "LIMINE_DIR",
    "/usr/local/share/limine",
))

COMMON_FORBIDDEN = [
    "smp_init",
    "mem_init",
    "gpu_init",
    "arch_x86_64_simd_enable",
    "idt_init",
    "tss_init",
    "exception_dispatch",
    "exception_probe_read8",
]

FORBIDDEN_8BIT = COMMON_FORBIDDEN + [
    "variant_cs_ip",
    "variant_ds_si",
    "variant_segment_address",
    "variant_offset16_add",
    "variant_offset16_add_sat",
    "variant_segment_fits",
    "variant_para_align16",
    "variant_page_dir_index",
    "variant_page_table_index",
    "variant_page_offset32",
    "variant_page_align",
    "variant_span32_ok",
    "variant_mul32_ok",
    "variant_descriptor_pack",
    "variant_gate_pack",
    "interrupt16_init",
    "interrupt16_self_test",
    "exception16_dispatch",
    "exception16_probe_linear",
    "sched16_init",
    "sched16_self_test",
    "priv16_init",
    "priv16_self_test",
    "blk16_init",
    "blk16_self_test",
    "net16_init",
    "net16_length_ok",
    "net16_self_test",
    "dma16_init",
    "dma16_self_test",
    "ipc16_init",
    "ipc16_self_test",
    "core16_init",
    "core16_self_test",
    "vid16_init",
    "vid16_self_test",
    "interrupt32_init",
    "interrupt32_self_test",
    "exception32_dispatch",
    "exception32_probe_read8",
    "sched32_init",
    "sched32_self_test",
    "priv32_init",
    "priv32_self_test",
    "blk32_init",
    "blk32_self_test",
    "net32_init",
    "net32_length_ok",
    "net32_self_test",
    "dma32_init",
    "dma32_self_test",
    "ipc32_init",
    "ipc32_self_test",
    "core32_init",
    "core32_self_test",
    "fb32_init",
    "fb32_self_test",
    "sched_init",
    "sched_on_tick",
    "sched_self_test",
    "process_init",
    "job_init",
    "job_launch",
    "syscall_init",
    "syscall_dispatch",
    "syscall_self_test",
    "block_queue_init",
    "block_queue_self_test",
    "net_diag_init",
    "net_diag_self_test",
    "bus_diag_init",
    "rtc_init",
    "dma_init",
    "dma_self_test",
    "audit_init",
    "audit_self_test",
    "ipc_init",
    "ipc_self_test",
    "syncprim_init",
    "syncprim_self_test",
    "devreg_init",
    "devreg_self_test",
    "coreinv_init",
    "coreinv_self_test",
    "condiag_init",
    "condiag_self_test",
    "textmetric_init",
    "textmetric_self_test",
    "type16_set_spacing",
    "type16_set_glyph",
    "type32_set_spacing",
    "type32_plot_char",
    "term16_init",
    "term16_self_test",
    "term16_complete",
    "term32_init",
    "term32_self_test",
    "termout_init",
    "termout_self_test",
    "klog_init",
    "klog_self_test",
    "termlog_init",
    "termsess_init",
    "termdiag_init",
    "termhelp_lookup",
    "term32_search",
    "variant_canonical_addr_ok",
    "variant_higher_half_ok",
    "variant_hhdm_bound_ok",
    "variant_kernel_base_ok",
]

FORBIDDEN_16BIT = COMMON_FORBIDDEN + [
    "variant_is_zero_page",
    "variant_zero_page_offset",
    "variant_bank_select",
    "variant_bank_offset",
    "variant_bank_compose",
    "variant_add8_wrap",
    "variant_add8_sat",
    "variant_sub8_sat",
    "variant_mul8_sat",
    "variant_bus_read8",
    "variant_bus_write8",
    "irq8_init",
    "irq8_self_test",
    "irq8_raise",
    "sched8_init",
    "sched8_self_test",
    "sched8_spawn_bg",
    "ipc8_wait",
    "priv8_init",
    "priv8_self_test",
    "blk8_init",
    "blk8_self_test",
    "net8_init",
    "net8_length_ok",
    "net8_self_test",
    "audit8_init",
    "audit8_self_test",
    "ipc8_init",
    "ipc8_self_test",
    "core8_init",
    "core8_self_test",
    "vid8_init",
    "vid8_self_test",
    "type8_set_spacing",
    "type8_set_origin",
    "term8_init",
    "term8_self_test",
    "term8_hint",
    "term32_init",
    "term32_self_test",
    "term32_search",
    "termout_init",
    "termout_self_test",
    "klog_init",
    "klog_self_test",
    "termlog_init",
    "termsess_init",
    "termdiag_init",
    "termhelp_lookup",
    "textmetric_init",
    "textmetric_self_test",
    "type32_set_spacing",
    "type32_plot_char",
    "variant_page_dir_index",
    "variant_page_table_index",
    "variant_page_offset32",
    "variant_page_align",
    "variant_span32_ok",
    "variant_mul32_ok",
    "variant_descriptor_pack",
    "variant_gate_pack",
    "interrupt32_init",
    "interrupt32_self_test",
    "exception32_dispatch",
    "exception32_probe_read8",
    "sched32_init",
    "sched32_self_test",
    "priv32_init",
    "priv32_self_test",
    "blk32_init",
    "blk32_self_test",
    "net32_init",
    "net32_length_ok",
    "net32_self_test",
    "dma32_init",
    "dma32_self_test",
    "ipc32_init",
    "ipc32_self_test",
    "core32_init",
    "core32_self_test",
    "fb32_init",
    "fb32_self_test",
    "sched_init",
    "sched_on_tick",
    "sched_self_test",
    "process_init",
    "job_init",
    "job_launch",
    "syscall_init",
    "syscall_dispatch",
    "syscall_self_test",
    "block_queue_init",
    "block_queue_self_test",
    "net_diag_init",
    "net_diag_self_test",
    "bus_diag_init",
    "rtc_init",
    "dma_init",
    "dma_self_test",
    "audit_init",
    "audit_self_test",
    "ipc_init",
    "ipc_self_test",
    "syncprim_init",
    "syncprim_self_test",
    "devreg_init",
    "devreg_self_test",
    "coreinv_init",
    "coreinv_self_test",
    "condiag_init",
    "condiag_self_test",
    "variant_canonical_addr_ok",
    "variant_higher_half_ok",
    "variant_hhdm_bound_ok",
    "variant_kernel_base_ok",
]

FORBIDDEN_32BIT = COMMON_FORBIDDEN + [
    "variant_is_zero_page",
    "variant_zero_page_offset",
    "variant_bank_select",
    "variant_bank_offset",
    "variant_bank_compose",
    "variant_add8_wrap",
    "variant_add8_sat",
    "variant_sub8_sat",
    "variant_mul8_sat",
    "variant_bus_read8",
    "variant_bus_write8",
    "irq8_init",
    "irq8_self_test",
    "sched8_init",
    "sched8_self_test",
    "sched8_spawn_bg",
    "ipc8_wait",
    "priv8_init",
    "priv8_self_test",
    "blk8_init",
    "blk8_self_test",
    "net8_init",
    "net8_length_ok",
    "net8_self_test",
    "audit8_init",
    "audit8_self_test",
    "ipc8_init",
    "ipc8_self_test",
    "core8_init",
    "core8_self_test",
    "vid8_init",
    "vid8_self_test",
    "type8_set_spacing",
    "type8_set_origin",
    "term8_init",
    "term8_self_test",
    "term8_hint",
    "term16_init",
    "term16_self_test",
    "term16_complete",
    "termout_init",
    "termout_self_test",
    "klog_init",
    "klog_self_test",
    "termlog_init",
    "termsess_init",
    "termdiag_init",
    "termhelp_lookup",
    "type16_set_spacing",
    "type16_set_glyph",
    "textmetric_init",
    "textmetric_self_test",
    "interrupt16_init",
    "interrupt16_self_test",
    "exception16_dispatch",
    "exception16_probe_linear",
    "sched16_init",
    "sched16_self_test",
    "priv16_init",
    "priv16_self_test",
    "blk16_init",
    "blk16_self_test",
    "net16_init",
    "net16_length_ok",
    "net16_self_test",
    "dma16_init",
    "dma16_self_test",
    "ipc16_init",
    "ipc16_self_test",
    "core16_init",
    "core16_self_test",
    "vid16_init",
    "vid16_self_test",
    "variant_cs_ip",
    "variant_ds_si",
    "variant_segment_address",
    "variant_offset16_add",
    "variant_offset16_add_sat",
    "variant_segment_fits",
    "variant_para_align16",
    "sched_init",
    "sched_on_tick",
    "sched_self_test",
    "process_init",
    "job_init",
    "job_launch",
    "syscall_init",
    "syscall_dispatch",
    "syscall_self_test",
    "block_queue_init",
    "block_queue_self_test",
    "net_diag_init",
    "net_diag_self_test",
    "bus_diag_init",
    "rtc_init",
    "dma_init",
    "dma_self_test",
    "audit_init",
    "audit_self_test",
    "ipc_init",
    "ipc_self_test",
    "syncprim_init",
    "syncprim_self_test",
    "devreg_init",
    "devreg_self_test",
    "coreinv_init",
    "coreinv_self_test",
    "condiag_init",
    "condiag_self_test",
    "variant_canonical_addr_ok",
    "variant_higher_half_ok",
    "variant_hhdm_bound_ok",
    "variant_kernel_base_ok",
]

FORBIDDEN_64BIT = [
    "variant_is_zero_page",
    "variant_zero_page_offset",
    "variant_bank_select",
    "variant_bank_offset",
    "variant_bank_compose",
    "variant_add8_wrap",
    "variant_add8_sat",
    "variant_sub8_sat",
    "variant_mul8_sat",
    "variant_bus_read8",
    "variant_bus_write8",
    "irq8_init",
    "irq8_self_test",
    "sched8_init",
    "sched8_self_test",
    "sched8_spawn_bg",
    "ipc8_wait",
    "priv8_init",
    "priv8_self_test",
    "blk8_init",
    "blk8_self_test",
    "net8_init",
    "net8_length_ok",
    "net8_self_test",
    "audit8_init",
    "audit8_self_test",
    "ipc8_init",
    "ipc8_self_test",
    "core8_init",
    "core8_self_test",
    "vid8_init",
    "vid8_self_test",
    "type8_set_spacing",
    "type8_set_origin",
    "term8_init",
    "term8_self_test",
    "term8_hint",
    "interrupt16_init",
    "interrupt16_self_test",
    "exception16_dispatch",
    "exception16_probe_linear",
    "sched16_init",
    "sched16_self_test",
    "priv16_init",
    "priv16_self_test",
    "blk16_init",
    "blk16_self_test",
    "net16_init",
    "net16_length_ok",
    "net16_self_test",
    "dma16_init",
    "dma16_self_test",
    "ipc16_init",
    "ipc16_self_test",
    "core16_init",
    "core16_self_test",
    "vid16_init",
    "vid16_self_test",
    "type16_set_spacing",
    "type16_set_glyph",
    "term16_init",
    "term16_self_test",
    "term16_complete",
    "variant_cs_ip",
    "variant_ds_si",
    "variant_segment_address",
    "variant_offset16_add",
    "variant_offset16_add_sat",
    "variant_segment_fits",
    "variant_para_align16",
    "variant_page_dir_index",
    "variant_page_table_index",
    "variant_page_offset32",
    "variant_descriptor_pack",
    "variant_gate_pack",
    "interrupt32_init",
    "interrupt32_self_test",
    "exception32_dispatch",
    "exception32_probe_read8",
    "sched32_init",
    "sched32_self_test",
    "priv32_init",
    "priv32_self_test",
    "blk32_init",
    "blk32_self_test",
    "net32_init",
    "net32_length_ok",
    "net32_self_test",
    "dma32_init",
    "dma32_self_test",
    "ipc32_init",
    "ipc32_self_test",
    "core32_init",
    "core32_self_test",
    "fb32_init",
    "fb32_self_test",
    "type32_set_spacing",
    "type32_plot_char",
    "term32_init",
    "term32_self_test",
    "term32_search",
]

REQUIRED_64BIT = [
    "variant_self_test",
    "variant_self_check_ok",
    "variant_canonical_addr_ok",
    "variant_higher_half_ok",
    "variant_kernel_base_ok",
    "variant_hhdm_bound_ok",
    "variant_dma_bound_ok",
    "variant_page_align64",
    "variant_page_bound_ok",
    "variant_extent_ok",
    "arch_x86_64_simd_enable",
    "smp_init",
    "mem_init",
    "gpu_init",
    "kmain",
    "shell_execute_line",
    "kernel64_profile_ready",
    "idt_init",
    "tss_init",
    "exception_dispatch",
    "exception_probe_read8",
    "exception_last_page_fault",
    "vmm_page_mapped",
    "sched_init",
    "sched_on_tick",
    "sched_tick_count",
    "sched_spawn",
    "sched_spawn_bg",
    "sched_sleep",
    "sched_yield",
    "sched_exit_slot",
    "sched_wait",
    "sched_reap",
    "sched_self_test",
    "process_init",
    "process_create",
    "process_exit",
    "process_wait",
    "process_reap",
    "job_init",
    "job_launch",
    "job_foreground",
    "job_background",
    "syscall_init",
    "syscall_dispatch",
    "syscall_enter_user",
    "syscall_user_pointer_ok",
    "syscall_get_star",
    "syscall_get_lstar",
    "syscall_self_test",
    "gdt_user_code_selector",
    "block_queue_init",
    "block_queue_submit",
    "block_queue_process",
    "block_queue_flush",
    "block_queue_self_test",
    "net_diag_init",
    "net_diag_self_test",
    "bus_diag_init",
    "bus_diag_self_test",
    "rtc_init",
    "rtc_self_test",
    "dma_init",
    "dma_submit",
    "dma_process",
    "dma_self_test",
    "audit_init",
    "audit_record",
    "audit_self_test",
    "ipc_init",
    "ipc_channel_open",
    "ipc_send",
    "ipc_self_test",
    "syncprim_init",
    "sync_mutex_create",
    "syncprim_self_test",
    "devreg_init",
    "devreg_register",
    "devreg_self_test",
    "coreinv_init",
    "coreinv_check",
    "inv_run",
    "coreinv_self_test",
    "condiag_init",
    "condiag_refresh",
    "condiag_self_test",
    "textmetric_init",
    "textmetric_set_spacing",
    "textmetric_pixel_offset",
    "textmetric_self_test",
    "termout_init",
    "termout_put",
    "termout_set_flags",
    "termout_pixel_offset",
    "termout_self_test",
    "klog_init",
    "klog_write",
    "klog_self_test",
    "termlog_init",
    "termlog_search",
    "termlog_self_test",
    "termsess_init",
    "termsess_select",
    "termsess_self_test",
    "termdiag_init",
    "termdiag_get",
    "termdiag_self_test",
    "termhelp_lookup",
    "termhelp_self_test",
]

REQUIRED_8BIT = [
    "variant_self_test",
    "variant_self_check_ok",
    "variant_mask8",
    "variant_word_narrow",
    "variant_reg_read8",
    "variant_reg_write8",
    "variant_bus_read8",
    "variant_bus_write8",
    "variant_is_zero_page",
    "variant_zero_page_offset",
    "variant_bank_select",
    "variant_bank_offset",
    "variant_bank_compose",
    "variant_add8_wrap",
    "variant_add8_sat",
    "variant_sub8_sat",
    "variant_mul8_sat",
    "irq8_init",
    "irq8_raise",
    "irq8_clear",
    "irq8_mask",
    "irq8_unmask",
    "irq8_pending_mask",
    "irq8_bank_status",
    "irq8_self_test",
    "sched8_init",
    "sched8_on_tick",
    "sched8_sleep",
    "sched8_yield",
    "sched8_spawn_bg",
    "sched8_exit_slot",
    "sched8_wait",
    "sched8_reap",
    "sched8_block",
    "ipc8_wait",
    "sched8_self_test",
    "priv8_init",
    "priv8_syscall",
    "priv8_enter_user",
    "priv8_port_allowed",
    "priv8_self_test",
    "blk8_init",
    "blk8_read",
    "blk8_write",
    "blk8_erase",
    "blk8_flush",
    "blk8_self_test",
    "net8_init",
    "net8_length_ok",
    "net8_push_rx",
    "net8_push_tx",
    "net8_tick",
    "net8_self_test",
    "audit8_init",
    "pwr8_enter_idle",
    "audit8_checksum",
    "audit8_record",
    "audit8_self_test",
    "ipc8_init",
    "ipc8_post",
    "sync8_try_lock",
    "con8_set_echo",
    "ipc8_self_test",
    "core8_init",
    "core8_check",
    "inv8_run",
    "core8_self_test",
    "vid8_init",
    "vid8_put_glyph",
    "glyph8_set_size",
    "type8_set_spacing",
    "type8_set_origin",
    "vid8_cell_index",
    "vid8_self_test",
    "term8_init",
    "term8_put",
    "term8_log",
    "term8_set_flags",
    "term8_hint",
    "term8_set_filter",
    "term8_hist_push",
    "term8_self_test",
    "kmain",
    "shell_execute_line",
]

REQUIRED_16BIT = [
    "variant_self_test",
    "variant_self_check_ok",
    "variant_mask16",
    "variant_offset16",
    "variant_offset16_add",
    "variant_offset16_add_sat",
    "variant_segment_fits",
    "variant_align16_up",
    "variant_para_align16",
    "variant_segment_address",
    "variant_cs_ip",
    "variant_ds_si",
    "interrupt16_init",
    "interrupt16_set_vector",
    "interrupt16_get_vector",
    "interrupt16_vector_linear",
    "interrupt16_linear_ok",
    "interrupt16_segment_limit_ok",
    "interrupt16_self_test",
    "exception16_dispatch",
    "exception16_probe_linear",
    "exception16_last",
    "exception16_last_trap",
    "sched16_init",
    "sched16_on_tick",
    "sched16_sleep",
    "sched16_yield",
    "sched16_spawn_bg",
    "sched16_exit_slot",
    "sched16_wait",
    "sched16_reap",
    "sched16_self_test",
    "priv16_init",
    "priv16_syscall",
    "priv16_enter_user",
    "priv16_segment_allowed",
    "priv16_self_test",
    "blk16_init",
    "blk16_read",
    "blk16_write",
    "blk16_flush",
    "blk16_lba_from_chs",
    "blk16_self_test",
    "net16_init",
    "net16_length_ok",
    "net16_queue_frame",
    "net16_send_frame",
    "net16_tick",
    "net16_self_test",
    "dma16_init",
    "dma16_setup",
    "dma16_start",
    "audit16_checksum",
    "dma16_self_test",
    "ipc16_init",
    "ipc16_send",
    "sync16_mutex_acquire",
    "tty16_set_mode",
    "ipc16_self_test",
    "core16_init",
    "core16_check",
    "inv16_run",
    "core16_self_test",
    "vid16_init",
    "vid16_set_mode",
    "mode16_set",
    "type16_set_spacing",
    "type16_set_glyph",
    "type16_set_margin",
    "vid16_self_test",
    "term16_init",
    "term16_put",
    "term16_log",
    "term16_set_flags",
    "term16_complete",
    "term16_set_filter",
    "term16_table_pad",
    "term16_self_test",
    "kmain",
    "shell_execute_line",
]

REQUIRED_32BIT = [
    "variant_self_test",
    "variant_self_check_ok",
    "variant_mask32",
    "variant_page_index",
    "variant_page_dir_index",
    "variant_page_table_index",
    "variant_page_offset32",
    "variant_page_align",
    "variant_span32_ok",
    "variant_mul32_ok",
    "variant_descriptor_pack",
    "variant_gate_pack",
    "interrupt32_init",
    "interrupt32_set_gate",
    "interrupt32_gate_pack",
    "interrupt32_type_attr",
    "interrupt32_self_test",
    "exception32_dispatch",
    "exception32_probe_read8",
    "exception32_last_page_fault",
    "sched32_init",
    "sched32_on_tick",
    "sched32_sleep",
    "sched32_yield",
    "sched32_spawn_bg",
    "sched32_exit_slot",
    "sched32_wait",
    "sched32_reap",
    "sched32_self_test",
    "priv32_init",
    "priv32_syscall",
    "priv32_enter_user",
    "priv32_user_code_descriptor",
    "priv32_self_test",
    "blk32_init",
    "blk32_submit",
    "blk32_process",
    "blk32_flush",
    "fs32_create",
    "fs32_read",
    "fs32_write",
    "fs32_stat",
    "fs32_remove",
    "blk32_self_test",
    "net32_init",
    "net32_length_ok",
    "net32_queue_rx",
    "net32_queue_tx",
    "net32_process",
    "net32_socket_open",
    "net32_bus_scan",
    "net32_self_test",
    "dma32_init",
    "dma32_submit",
    "dma32_process",
    "audit32_record",
    "dma32_self_test",
    "ipc32_init",
    "ipc32_post",
    "sync32_mutex_try",
    "drv32_register",
    "ipc32_self_test",
    "core32_init",
    "core32_check",
    "inv32_run",
    "core32_self_test",
    "fb32_init",
    "fb32_set_mode",
    "gpu32_set_cursor",
    "fb32_pixel_offset",
    "type32_set_spacing",
    "type32_plot_char",
    "fb32_self_test",
    "term32_init",
    "term32_put",
    "term32_log",
    "term32_set_flags",
    "term32_search",
    "term32_set_theme",
    "term32_set_filter",
    "term32_self_test",
    "kmain",
    "shell_execute_line",
]


class Failure(Exception):
    pass


def qemu_path(path):
    return str(path).replace("\\", "/")


def which(name):
    found = shutil.which(name)
    if not found:
        raise Failure("missing tool " + name)
    return found


def elf_symbol_names(path):
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        raise Failure(str(path) + " is not ELF")
    if data[4] != 2:
        raise Failure(str(path) + " is not ELF64")
    e_shoff = struct.unpack_from("<Q", data, 40)[0]
    e_shentsize = struct.unpack_from("<H", data, 58)[0]
    e_shnum = struct.unpack_from("<H", data, 60)[0]
    e_shstrndx = struct.unpack_from("<H", data, 62)[0]
    shstr = e_shoff + e_shstrndx * e_shentsize
    shstr_off = struct.unpack_from("<Q", data, shstr + 24)[0]
    shstr_size = struct.unpack_from("<Q", data, shstr + 32)[0]
    shstrtab = data[shstr_off:shstr_off + shstr_size]
    symtab_off = None
    symtab_size = None
    strtab_off = None
    strtab_size = None
    for i in range(e_shnum):
        sh = e_shoff + i * e_shentsize
        name_off = struct.unpack_from("<I", data, sh)[0]
        sh_type = struct.unpack_from("<I", data, sh + 4)[0]
        name = shstrtab[name_off:].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        offset = struct.unpack_from("<Q", data, sh + 24)[0]
        size = struct.unpack_from("<Q", data, sh + 32)[0]
        if name == ".symtab" and sh_type == 2:
            symtab_off = offset
            symtab_size = size
        if name == ".strtab" and sh_type == 3:
            strtab_off = offset
            strtab_size = size
    if symtab_off is None or strtab_off is None:
        raise Failure(str(path) + " missing symbol table")
    strtab = data[strtab_off:strtab_off + strtab_size]
    names = set()
    entry = 24
    for off in range(0, symtab_size, entry):
        st_name = struct.unpack_from("<I", data, symtab_off + off)[0]
        if st_name == 0:
            continue
        name = strtab[st_name:].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        if name:
            names.add(name)
    return names


def check_symbols(label, path, required, forbidden):
    names = elf_symbol_names(path)
    missing = [n for n in required if n not in names]
    leaked = [n for n in forbidden if n in names]
    if missing:
        raise Failure(label + " missing symbols: " + ", ".join(missing))
    if leaked:
        raise Failure(label + " leaked symbols: " + ", ".join(leaked))
    print(label + ": symbols ok (" + str(len(required)) + " required, " +
          str(len(forbidden)) + " forbidden)")


def rel_from_root(path):
    return qemu_path(path.resolve().relative_to(ROOT.resolve()))


def build_smoke_iso(kernel_elf, iso_path):
    root = WORK / ("iso_" + iso_path.stem)
    if root.exists():
        shutil.rmtree(root)
    boot = root / "boot"
    efi = root / "EFI" / "BOOT"
    boot.mkdir(parents=True)
    efi.mkdir(parents=True)
    shutil.copy2(kernel_elf, boot / "kernel.elf")
    shutil.copy2(ROOT / "limine.conf", root / "limine.conf")
    for name in ("limine-bios.sys", "limine-bios-cd.bin", "limine-uefi-cd.bin"):
        src = LIMINE_DIR / name
        if not src.exists():
            raise Failure("missing Limine file " + str(src))
        shutil.copy2(src, boot / name)
    efi_src = LIMINE_DIR / "BOOTX64.EFI"
    if not efi_src.exists():
        raise Failure("missing Limine file " + str(efi_src))
    shutil.copy2(efi_src, efi / "BOOTX64.EFI")
    if iso_path.exists():
        iso_path.unlink()
    xorriso = which("xorriso")
    limine = which("limine")
    root_arg = rel_from_root(root)
    iso_arg = rel_from_root(iso_path)
    proc = subprocess.run([
        xorriso, "-as", "mkisofs",
        "-b", "boot/limine-bios-cd.bin",
        "-no-emul-boot",
        "-boot-load-size", "4",
        "-boot-info-table",
        "--efi-boot", "boot/limine-uefi-cd.bin",
        "-efi-boot-part",
        "--efi-boot-image",
        "--protective-msdos-label",
        root_arg,
        "-o", iso_arg,
    ], cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if proc.returncode != 0:
        detail = (proc.stderr or proc.stdout or "").strip()
        raise Failure("xorriso failed for " + iso_path.name + "\n" + detail[-800:])
    subprocess.check_call([limine, "bios-install", iso_arg],
                          cwd=str(ROOT), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def serial_connect(port, timeout=12.0):
    deadline = time.time() + timeout
    last_err = None
    while time.time() < deadline:
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            sock.connect(("127.0.0.1", port))
            sock.settimeout(1.0)
            return sock
        except OSError as exc:
            last_err = exc
            sock.close()
            time.sleep(0.1)
    raise Failure("serial TCP connect failed on " + str(port) + ": " + str(last_err))


def serial_read_all(sock, buf):
    try:
        chunk = sock.recv(4096)
        if chunk:
            buf.append(chunk.decode("latin1", errors="replace"))
    except socket.timeout:
        pass
    except (ConnectionResetError, ConnectionAbortedError, BrokenPipeError) as exc:
        raise Failure("serial connection closed\n" + "".join(buf)[-800:]) from exc
    return "".join(buf)


def wait_serial(sock, buf, text, timeout=20.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        data = serial_read_all(sock, buf)
        if text in data:
            return data
        time.sleep(0.05)
    raise Failure("timed out waiting for " + repr(text) + "\n" + "".join(buf)[-800:])


def send_line(sock, line):
    sock.sendall((line + "\n").encode("ascii"))


def has_shell_prompt(text):
    return (
        "> " in text
        or "store> " in text
        or "# " in text
        or "$ " in text
        or "  #  " in text
        or "  $  " in text
        or "@kernel:" in text
        or "@kernel" in text
    )


def run_command(sock, buf, line, expect, pause=0.35):
    before = len("".join(buf))
    send_line(sock, line)
    deadline = time.time() + 8.0
    while time.time() < deadline:
        data = serial_read_all(sock, buf)
        out = data[before:]
        if expect in out and has_shell_prompt(out):
            time.sleep(pause)
            return serial_read_all(sock, buf)[before:]
        time.sleep(0.05)
    out = "".join(buf)[before:]
    if expect not in out:
        raise Failure("command " + repr(line) + " missing " + repr(expect) + "\n" + out[-800:])
    return out


def start_qemu(iso_path, port, smp=1, memory_mb=128):
    cmd = [
        which("qemu-system-x86_64"),
        "-M", "q35",
        "-smp", str(smp),
        "-m", str(memory_mb),
        "-cdrom", qemu_path(iso_path.resolve()),
        "-device", "virtio-gpu-pci",
        "-serial", "tcp:127.0.0.1:" + str(port) + ",server,nowait",
        "-display", "none",
        "-no-reboot",
    ]
    return subprocess.Popen(cmd, cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def stop_proc(proc):
    if proc is None:
        return
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                pass
    if os.name == "nt":
        subprocess.run(
            ["taskkill", "/F", "/IM", "qemu-system-x86_64.exe"],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
    time.sleep(0.3)


def smoke_variant(name, kernel, required, forbidden, boot_marker, checks,
                  self_check="self-ok", smp=1, memory_mb=128, boot_timeout=25.0):
    print("--- " + name + " ---")
    if not kernel.exists():
        raise Failure("missing " + str(kernel))
    check_symbols(name, kernel, required, forbidden)
    iso_path = WORK / (name + ".iso")
    build_smoke_iso(kernel, iso_path)
    port = SERIAL_PORTS[name]
    qemu = None
    sock = None
    try:
        qemu = start_qemu(iso_path, port, smp=smp, memory_mb=memory_mb)
        time.sleep(1.5)
        if qemu.poll() is not None:
            err = b""
            if qemu.stderr is not None:
                err = qemu.stderr.read()
            raise Failure(name + " QEMU exited early: " + err.decode("latin1", errors="replace")[-800:])
        sock = serial_connect(port, timeout=20.0)
        buf = []
        boot = wait_serial(sock, buf, boot_marker, timeout=boot_timeout)
        if self_check not in boot:
            wait_serial(sock, buf, self_check, timeout=20.0)
        prompt_deadline = time.time() + 20.0
        while time.time() < prompt_deadline:
            data = serial_read_all(sock, buf)
            if has_shell_prompt(data):
                break
            time.sleep(0.05)
        else:
            raise Failure("timed out waiting for shell prompt\n" + "".join(buf)[-800:])
        print(name + ": self-check ok")
        for line, expect in checks:
            out = run_command(sock, buf, line, expect)
            print(name + ": " + (line if line else "<empty>") + " ok")
            if expect not in out:
                raise Failure(name + " " + repr(line) + " failed")
    finally:
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass
        stop_proc(qemu)
    print(name + ": PASS")


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    if not LIMINE_DIR.exists():
        raise Failure("LIMINE_DIR missing: " + str(LIMINE_DIR))
    if (ROOT / "arch" / "32_64").exists() or (ROOT / "build" / "32_64").exists():
        raise Failure("arch/32_64 or build/32_64 must stay absent")

    smoke_variant(
        "8bit",
        ROOT / "build" / "8bit" / "kernel.elf",
        REQUIRED_8BIT,
        FORBIDDEN_8BIT,
        "boot8: 8bit",
        [
            ("regs8", "a=0"),
            ("load8 65", "> "),
            ("regs8", "a=65"),
            ("load8", "> "),
            ("regs8", "a=65"),
            ("add8", "> "),
            ("regs8", "a=65"),
            ("add8 notanumber", "> "),
            ("regs8", "a=65"),
            ("load8 240", "> "),
            ("bank8 2", "> "),
            ("regs8", "bank=2"),
            ("regs8", "compose=752"),
            ("add8 32", "> "),
            ("regs8", "a=16"),
            ("load8 240", "> "),
            ("sat8 32", "> "),
            ("regs8", "a=255"),
            ("bound8", "zp-ok=1"),
            ("bound8", "zp-bad=0"),
            ("bound8", "ext-ok=1"),
            ("bound8", "ext-bad=0"),
            ("bound8", "wrap=16"),
            ("bound8", "sat=255"),
            ("irq8", "pending="),
            ("irq8", "timer=1"),
            ("irq8", "line-bank=1"),
            ("irq8", "serial-mask=1"),
            ("irq8", "cleared=1"),
            ("regs8", "irq-bank="),
            ("sched8", "sched8 cur="),
            ("sched8", "slots=8"),
            ("sched8", "run="),
            ("sched8", "bg="),
            ("bg8", "bg8 id="),
            ("jobs8", "jobs8 run="),
            ("jobs8", "blocked="),
            ("wait8", "wait8 code="),
            ("tick8", "tick8 ticks="),
            ("tick8", "preempt="),
            ("sleep8 2", "sleep8 delay=2"),
            ("sleep8 2", "sleeping="),
            ("priv8", "priv8 mode="),
            ("priv8", "user=1"),
            ("priv8", "port-low=0"),
            ("priv8", "port-hi=1"),
            ("syscall8", "syscall8 nr="),
            ("syscall8", "denied=1"),
            ("blk8", "blk8 sectors="),
            ("blk8", "value=165"),
            ("blk8", "dirty="),
            ("blk8", "status="),
            ("store8", "store8 erased=255"),
            ("store8", "erases="),
            ("store8", "status="),
            ("net8", "net8 rx="),
            ("net8", "tx="),
            ("net8", "lsr="),
            ("net8", "status="),
            ("io8", "io8 uptime="),
            ("io8", "cmds="),
            ("io8", "bank-ok=1"),
            ("io8", "port-ok=1"),
            ("pwr8", "pwr8 state=0"),
            ("pwr8", "events="),
            ("pwr8", "status="),
            ("audit8", "audit8 sum=68"),
            ("audit8", "events="),
            ("audit8", "bank-ok=1"),
            ("ipc8", "ipc8 mail=90"),
            ("ipc8", "signal=1"),
            ("ipc8", "status="),
            ("sync8", "sync8 held=1"),
            ("sync8", "contend="),
            ("sync8", "free=1"),
            ("con8", "con8 echo=1"),
            ("con8", "line=2"),
            ("con8", "status="),
            ("core8", "core8 ok=1"),
            ("core8", "faults=0"),
            ("core8", "mask="),
            ("core8", "slots=8"),
            ("inv8", "inv8 ok=1"),
            ("inv8", "faults=0"),
            ("inv8", "status="),
            ("vid8", "vid8 rows=8"),
            ("vid8", "cols=16"),
            ("vid8", "pal=2"),
            ("vid8", "ch=75"),
            ("glyph8", "glyph8 w=8"),
            ("glyph8", "h=8"),
            ("glyph8", "status="),
            ("type8", "type8 gw=8"),
            ("type8", "gap=2"),
            ("type8", "word=8"),
            ("type8", "line=12"),
            ("type8", "origin=3,3"),
            ("type8", "step=10"),
            ("type8", "stride="),
            ("type8", "idx="),
            ("type8", "status="),
            ("term8", "term8 wrap=1"),
            ("term8", "scroll=1"),
            ("term8", "level=1"),
            ("term8", "wraps=1"),
            ("term8", "ch=65"),
            ("term8", "status="),
            ("hint8", "hint8 hits="),
            ("hint8", "tag="),
            ("hint8", "filter="),
            ("filter8", "filter8 min=0"),
            ("filter8", "tags=IWE"),
            ("hist8", "hist8 count="),
            ("hist8", "last="),
            ("arch", "self-ok"),
        ],
        self_check="self-ok",
    )
    smoke_variant(
        "16bit",
        ROOT / "build" / "16bit" / "kernel.elf",
        REQUIRED_16BIT,
        FORBIDDEN_16BIT,
        "boot16: 16bit",
        [
            ("segs16", "cs:ip="),
            ("segs16", "para="),
            ("segs16", "limit-ok=1"),
            ("segs16", "range-ok=1"),
            ("step16", "> "),
            ("segs16", "ip=0"),
            ("step16 0", "> "),
            ("segs16", "ip=0"),
            ("step16 bad", "> "),
            ("segs16", "ip=0"),
            ("step16 19", "> "),
            ("segs16", "ip=19"),
            ("segs16", "para=16"),
            ("step16 65501", "> "),
            ("segs16", "ip=65520"),
            ("step16 32", "> "),
            ("segs16", "ip=16"),
            ("vec16", "count=256"),
            ("vec16", "linear="),
            ("vec16", "limit-ok=1"),
            ("vec16", "range-ok=1"),
            ("trap16", "trap16 name=#BP"),
            ("trap16", "trap=1"),
            ("trap16", "recovered=1"),
            ("trap16", "fault=#GP"),
            ("bound16", "wrap=16"),
            ("bound16", "para=16"),
            ("bound16", "align=20"),
            ("bound16", "csip=32000"),
            ("bound16", "ext-ok=1"),
            ("bound16", "ext-bad=0"),
            ("bound16", "real-ok=1"),
            ("bound16", "real-bad=0"),
            ("sched16", "sched16 cur="),
            ("sched16", "cs:ip="),
            ("sched16", "run="),
            ("bg16", "bg16 id="),
            ("jobs16", "jobs16 run="),
            ("wait16", "wait16 code="),
            ("tick16", "tick16 ticks="),
            ("tick16", "timer-vec=28"),
            ("sleep16 2", "sleep16 delay=2"),
            ("sleep16 2", "sleeping="),
            ("priv16", "priv16 tier="),
            ("priv16", "user=1"),
            ("priv16", "seg-ok=1"),
            ("priv16", "seg-bad=0"),
            ("syscall16", "syscall16 nr="),
            ("syscall16", "denied=1"),
            ("syscall16", "far-bad=1"),
            ("blk16", "blk16 sectors="),
            ("blk16", "bytes=512"),
            ("blk16", "off-ok=1"),
            ("blk16", "off-bad=0"),
            ("sect16", "sect16 cyl="),
            ("sect16", "flushes="),
            ("sect16", "status="),
            ("net16", "net16 len="),
            ("net16", "range-ok=1"),
            ("net16", "range-bad=0"),
            ("net16", "status="),
            ("time16", "time16 ticks="),
            ("time16", "rtc="),
            ("time16", "status="),
            ("dma16", "dma16 channels="),
            ("dma16", "range-ok=1"),
            ("dma16", "range-bad=0"),
            ("dma16", "status="),
            ("audit16", "audit16 sum="),
            ("audit16", "events="),
            ("audit16", "status="),
            ("ipc16", "ipc16 depth="),
            ("ipc16", "code=9"),
            ("ipc16", "range-ok=1"),
            ("ipc16", "status="),
            ("sync16", "sync16 held="),
            ("sync16", "contend="),
            ("sync16", "free=1"),
            ("tty16", "tty16 mode=1"),
            ("tty16", "echo=1"),
            ("tty16", "cols=80"),
            ("core16", "core16 ok=1"),
            ("core16", "faults=0"),
            ("core16", "mask="),
            ("core16", "tasks=8"),
            ("inv16", "inv16 ok=1"),
            ("inv16", "faults=0"),
            ("inv16", "status="),
            ("vid16", "vid16 mode=1"),
            ("vid16", "cols=80"),
            ("vid16", "range-ok=1"),
            ("mode16", "mode16 mode=0"),
            ("mode16", "cols=40"),
            ("type16", "type16 gw=8"),
            ("type16", "adv=10"),
            ("type16", "gap=2"),
            ("type16", "word=14"),
            ("type16", "line=12"),
            ("type16", "margin=3,3"),
            ("type16", "range-ok=1"),
            ("type16", "status="),
            ("term16", "term16 wrap=1"),
            ("term16", "scroll=1"),
            ("term16", "level=1"),
            ("term16", "wraps=1"),
            ("term16", "seg=47104"),
            ("term16", "ch=66"),
            ("term16", "status="),
            ("hint16", "hint16 hits="),
            ("hint16", "filter="),
            ("filter16", "filter16 min=0"),
            ("filter16", "tags=IDWET"),
            ("hist16", "hist16 count="),
            ("table16", "table16 pad=12"),
            ("arch", "self-ok"),
        ],
        self_check="self-ok",
    )
    smoke_variant(
        "32bit",
        ROOT / "build" / "32bit" / "kernel.elf",
        REQUIRED_32BIT,
        FORBIDDEN_32BIT,
        "boot32: 32bit",
        [
            ("page32", "pdi="),
            ("page32", "pti="),
            ("page32", "aligned="),
            ("page32", "off=128"),
            ("page32", "gate=1"),
            ("map32", "> "),
            ("page32", "cr3=3221225472"),
            ("map32 0", "> "),
            ("page32", "cr3=3221225472"),
            ("map32 bad", "> "),
            ("page32", "cr3=3221225472"),
            ("map32 4096", "> "),
            ("page32", "cr3=3221229568"),
            ("bound32", "align=3225423872"),
            ("bound32", "pdi=769"),
            ("bound32", "pti=1"),
            ("bound32", "off=128"),
            ("bound32", "desc=1"),
            ("bound32", "gate=1"),
            ("bound32", "ext-ok=1"),
            ("bound32", "ext-bad=0"),
            ("exc32", "exc32 name="),
            ("exc32", "vector="),
            ("exc32", "int=1"),
            ("exc32", "trap=1"),
            ("exc32", "task=1"),
            ("exc32", "present=1"),
            ("exc32", "dpl=0"),
            ("pf32", "pf32 cr2="),
            ("pf32", "present="),
            ("pf32", "recovered=1"),
            ("pf32", "pdi="),
            ("pf32", "pti="),
            ("pf32", "probe-ok=0"),
            ("pf32", "probe-bad=-1"),
            ("sched32", "sched32 cur="),
            ("sched32", "esp0="),
            ("sched32", "run="),
            ("bg32", "bg32 id="),
            ("jobs32", "jobs32 run="),
            ("wait32", "wait32 code="),
            ("tick32", "tick32 ticks="),
            ("tick32", "timer-vec=32"),
            ("sleep32 2", "sleep32 delay=2"),
            ("sleep32 2", "sleeping="),
            ("ring32", "ring32 ring=3"),
            ("ring32", "user=1"),
            ("ring32", "dpl=3"),
            ("ring32", "kern-deny=0"),
            ("syscall32", "syscall32 nr="),
            ("syscall32", "denied=1"),
            ("syscall32", "vec=128"),
            ("syscall32", "dpl=3"),
            ("blk32", "blk32 sectors="),
            ("blk32", "depth="),
            ("blk32", "writes="),
            ("blk32", "status="),
            ("fs32", "fs32 entries="),
            ("fs32", "name=demo"),
            ("fs32", "removed=0"),
            ("net32", "net32 rx="),
            ("net32", "tx="),
            ("net32", "link="),
            ("net32", "status="),
            ("bus32", "bus32 pci="),
            ("bus32", "ticks="),
            ("bus32", "status="),
            ("dma32", "dma32 ring="),
            ("dma32", "done="),
            ("dma32", "wdog="),
            ("dma32", "status="),
            ("audit32", "audit32 events="),
            ("audit32", "dropped="),
            ("audit32", "status="),
            ("ipc32", "ipc32 depth="),
            ("ipc32", "tag="),
            ("ipc32", "status="),
            ("sync32", "sync32 held="),
            ("sync32", "contend="),
            ("sync32", "free=1"),
            ("drv32", "drv32 count="),
            ("drv32", "name=tty"),
            ("drv32", "opens="),
            ("core32", "core32 ok=1"),
            ("core32", "faults=0"),
            ("core32", "mask="),
            ("core32", "tasks=8"),
            ("inv32", "inv32 ok=1"),
            ("inv32", "faults=0"),
            ("inv32", "status="),
            ("fb32", "fb32 w=320"),
            ("fb32", "h=200"),
            ("fb32", "pitch=1280"),
            ("fb32", "fills="),
            ("fb32", "blits="),
            ("gpu32", "gpu32 active=1"),
            ("gpu32", "cursor=3,5"),
            ("gpu32", "cmds="),
            ("type32", "type32 gw=8"),
            ("type32", "adv=10"),
            ("type32", "gap=2"),
            ("type32", "word=8"),
            ("type32", "lead=14"),
            ("type32", "pitch=1280"),
            ("type32", "off="),
            ("type32", "glyphs="),
            ("type32", "status="),
            ("term32", "term32 wrap=1"),
            ("term32", "scroll=1"),
            ("term32", "ansi=1"),
            ("term32", "level=3"),
            ("term32", "dirty="),
            ("term32", "wraps=1"),
            ("term32", "logs=1"),
            ("term32", "ch=67"),
            ("term32", "status="),
            ("search32", "search32 hits="),
            ("theme32", "theme32 id=0"),
            ("theme32", "ansi=1"),
            ("filter32", "filter32 min=0"),
            ("filter32", "tags=IDWETSF"),
            ("table32", "table32 pad=16"),
            ("table32", "progress=40"),
            ("arch", "self-ok"),
        ],
        self_check="self-ok",
    )

    checks_64 = [
        ("arch", "arch:"),
        ("arch", "64bit"),
        ("arch", "self-ok: yes"),
        ("width", "width:"),
        ("width", "64"),
        ("bound64", "canon-ok=1"),
        ("bound64", "canon-bad=0"),
        ("bound64", "hh-ok=1"),
        ("bound64", "base-ok=1"),
        ("bound64", "hhdm-ok=1"),
        ("bound64", "hhdm-bad=0"),
        ("bound64", "dma-ok=1"),
        ("bound64", "dma-bad=0"),
        ("bound64", "page-ok=1"),
            ("bound64", "align=ffffffff80000000"),
        ("bound64", "ext-ok=1"),
        ("bound64", "ext-bad=0"),
        ("exc", "exc name="),
        ("exc", "vector="),
        ("exc", "count="),
        ("pf", "pf cr2="),
        ("pf", "present="),
        ("pf", "recovered=1"),
        ("pf", "map-ok=1"),
        ("pf", "map-bad=0"),
        ("pf", "probe-ok=0"),
        ("pf", "probe-bad=-1"),
        ("sched", "sched cur="),
        ("sched", "run="),
        ("sched", "preempt="),
        ("tasks", "tasks count="),
        ("tasks", "cur="),
        ("sleep 2", "sleep delay=2"),
        ("sleep 2", "sleeping="),
        ("sleep 1 &", "["),
        ("jobs", "jobs count="),
        ("fg 1", "fg id="),
        ("bg 1", "bg "),
        ("ring", "ring ring=3"),
        ("ring", "user=1"),
        ("ring", "cs="),
        ("usermode", "usermode ring=3"),
        ("usermode", "ptr-ok=1"),
        ("usermode", "ptr-bad=0"),
        ("usermode", "sce=1"),
        ("syscall", "syscall nr="),
        ("syscall", "denied=1"),
        ("blk", "blk depth="),
        ("blk", "dirty="),
        ("blk", "synced=1"),
        ("rfs", "rfs mounted="),
        ("rfs", "flush=1"),
        ("bus", "bus pci="),
        ("bus", "acpi="),
        ("bus", "scan=1"),
        ("time", "time uptime="),
        ("time", "ticks="),
        ("time", "wall="),
        ("status", "status last="),
        ("status", "history="),
        ("status", "net="),
        ("dma", "dma ring="),
        ("dma", "xfers="),
        ("dma", "power="),
        ("dma", "wdog="),
        ("audit", "audit events="),
        ("audit", "dropped="),
        ("audit", "stamp="),
        ("ipc", "ipc channels="),
        ("ipc", "sent="),
        ("ipc", "tag=42"),
        ("sync", "sync mutex-contend="),
        ("sync", "sem-waits="),
        ("sync", "barrier-rel="),
        ("drv", "drv count="),
        ("drv", "name=console"),
        ("drv", "echo=1"),
        ("coreinv", "coreinv ok=1"),
        ("coreinv", "faults=0"),
        ("coreinv", "mask="),
        ("coreinv", "tasks=16"),
        ("inv", "inv ok=1"),
        ("inv", "faults=0"),
        ("inv", "status="),
        ("con", "con echo=1"),
        ("con", "cols="),
        ("con", "ansi=1"),
        ("con", "pitch="),
        ("con", "gap="),
        ("con", "lead="),
        ("con", "margin="),
        ("con", "status=0"),
        ("type", "type gw=8"),
        ("type", "adv=10"),
        ("type", "gap=2"),
        ("type", "word=8"),
        ("type", "lead=14"),
        ("type", "margin=24,24,24,24"),
        ("type", "pitch="),
        ("type", "off="),
        ("type", "status=0"),
        ("term", "term wrap=1"),
        ("term", "scroll=1"),
        ("term", "ansi=1"),
        ("term", "wraps=1"),
        ("term", "ch=84"),
        ("term", "status=0"),
        ("klog", "klog count="),
        ("klog", "level=2"),
        ("klog", "uptime="),
        ("klog", "ticks="),
        ("klog", "tag="),
        ("klog", "status="),
        ("man mem", "man topic=mem"),
        ("theme", "theme id=0"),
        ("hsearch", "hsearch hits="),
        ("tty", "tty id="),
        ("split", "split mode="),
        ("top", "top tasks="),
        ("cpuinfo", "cpuinfo cpus="),
        ("memview", "memview used="),
        ("fsview", "fsview files="),
        ("netstat", "netstat ready="),
        ("dmesg", "dmesg count="),
        ("perf", "perf ticks="),
        ("", "@kernel:"),
        ("nosuchcapabilitycmd", "Unknown command:"),
        ("nosuchcapabilitycmd", "suggestions:"),
        ("arch", "self-ok: yes"),
    ]
    smoke_variant(
        "64bit",
        ROOT / "build" / "64bit" / "kernel.elf",
        REQUIRED_64BIT,
        FORBIDDEN_64BIT,
        "Kernel initialized.",
        checks_64,
        self_check="self-ok: yes",
        smp=2,
        memory_mb=512,
        boot_timeout=40.0,
    )
    smoke_variant(
        "default",
        ROOT / "build" / "kernel.elf",
        REQUIRED_64BIT,
        FORBIDDEN_64BIT,
        "Kernel initialized.",
        checks_64,
        self_check="self-ok: yes",
        smp=2,
        memory_mb=512,
        boot_timeout=40.0,
    )
    placed = ROOT / "build" / "iso_root" / "boot" / "kernel.elf"
    if placed.exists():
        if placed.read_bytes() != (ROOT / "build" / "kernel.elf").read_bytes():
            raise Failure("boot():/boot/kernel.elf does not match build/kernel.elf")
        print("default: boot placement matches build/kernel.elf")

    print("PASS")
    print("8bit, 16bit, 32bit, 64bit, and default capability smoke checks succeeded")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Failure as exc:
        print("FAIL: " + str(exc), file=sys.stderr)
        sys.exit(1)
    except subprocess.CalledProcessError as exc:
        print("FAIL: command failed " + str(exc), file=sys.stderr)
        sys.exit(1)
