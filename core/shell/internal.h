#ifndef CORE_SHELL_INTERNAL_H
#define CORE_SHELL_INTERNAL_H

#include "../shell.h"
#include "../../arch/x86_64/pit.h"
#include "../../arch/x86_64/exception.h"
#include "../../block/block.h"
#include "../../block/queue.h"
#include "../../drivers/console/console.h"
#include "../../drivers/pci/pci.h"
#include "../../drivers/storage/ahci.h"
#include "../../fs/vfs.h"
#include "../../net/net.h"
#include "../../net/diag.h"
#include "../../drivers/bus/bus.h"
#include "../../drivers/bus/rtc.h"
#include "../store.h"
#include "../auth.h"
#include "../smp.h"
#include "../sched.h"
#include "../process.h"
#include "../job.h"
#include "../syscall.h"
#include "../memory.h"
#include "../gpu.h"
#include "../gui.h"
#include "../dma.h"
#include "../audit.h"
#include "../ipc.h"
#include "../syncprim.h"
#include "../coreinv.h"
#include "../condiag.h"
#include "../textmetric.h"
#include "../termout.h"
#include "../klog.h"
#include "../termlog.h"
#include "../termsess.h"
#include "../termdiag.h"
#include "../termhelp.h"
#include "../../drivers/devreg.h"
#include "../../arch/x86_64/gdt.h"
#include "../../arch/x86_64/tss.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"
#include "../../arch/variant.h"

#define SHELL_LINE_MAX 128U
#define SHELL_CAT_BUF_MAX 4096U
#define SHELL_STAGE_MAX 128U
#define SHELL_HISTORY_MAX 16U
#define SHELL_ENV_MAX 16U
#define SHELL_ENV_NAME_MAX 32U
#define SHELL_ENV_VAL_MAX 64U
#define SHELL_ALIAS_MAX 16U
#define SHELL_ALIAS_NAME_MAX 24U
#define SHELL_ALIAS_VAL_MAX 80U
#define SHELL_SCRIPT_DEPTH_MAX 4U
#define SHELL_TEXT_LINES_MAX 64U
#define SHELL_TEXT_LINE_MAX 160U
#define SHELL_ALIASES_FILE "/aliases.cfg"

enum chain_op {
    CHAIN_END = 0,
    CHAIN_SEQ = 1,
    CHAIN_AND = 2
};

enum redirect_mode {
    REDIRECT_NONE = 0,
    REDIRECT_WRITE = 1,
    REDIRECT_APPEND = 2
};

enum entry_filter_mode {
    FILTER_ALL = 0,
    FILTER_FILE = 1,
    FILTER_DIR = 2
};

enum entry_sort_mode {
    SORT_NONE = 0,
    SORT_NAME = 1,
    SORT_SIZE = 2
};

enum esc_state {
    ESC_NONE = 0,
    ESC_BRACKET = 1
};

enum shell_color_role {
    COLOR_DEFAULT = 0,
    COLOR_COMMAND = 1,
    COLOR_FLAG = 2,
    COLOR_DATA = 3,
    COLOR_OK = 4,
    COLOR_WARN = 5,
    COLOR_ERROR = 6
};

struct list_options {
    enum entry_filter_mode filter;
    enum entry_sort_mode sort;
    char prefix[VFS_NAME_MAX];
};

struct find_options {
    enum entry_filter_mode filter;
    enum entry_sort_mode sort;
    char prefix[VFS_NAME_MAX];
    char name_substr[VFS_NAME_MAX];
};

struct shell_env_entry {
    char name[SHELL_ENV_NAME_MAX];
    char value[SHELL_ENV_VAL_MAX];
    int active;
};

struct shell_alias_entry {
    char name[SHELL_ALIAS_NAME_MAX];
    char expansion[SHELL_ALIAS_VAL_MAX];
    int active;
};

extern spinlock_t shell_lock;
extern char line_buffer[SHELL_LINE_MAX];
extern unsigned int line_length;
extern unsigned int cursor_pos;
extern enum esc_state escape_state;
extern char history_entries[SHELL_HISTORY_MAX][SHELL_LINE_MAX];
extern size_t history_count;
extern int history_nav_index;
extern char continue_buffer[SHELL_LINE_MAX];
extern unsigned int continue_length;
extern int history_search_active;
extern struct shell_env_entry env_table[SHELL_ENV_MAX];
extern struct shell_alias_entry alias_table[SHELL_ALIAS_MAX];
extern unsigned int script_depth;
extern char capture_buffer[SHELL_CAT_BUF_MAX];
extern size_t capture_length;
extern int capture_active;
extern int plain_output;
extern char pipe_input_buffer[SHELL_CAT_BUF_MAX];
extern size_t pipe_input_length;
extern int pipe_input_active;
extern int shell_last_status;
extern enum shell_color_role active_color_role;
extern const char *const shell_command_names[];
extern const size_t shell_command_count;

const char *color_role_seq(enum shell_color_role role);
void shell_set_color_role(enum shell_color_role role);
void shell_reset_color_role(void);
void shell_emit_putc(char c);
void shell_emit_puts(const char *s);
void shell_emit_put_dec(uint64_t val);
void shell_emit_put_hex16(uint16_t val);
void shell_emit_flag_puts(const char *s);
void shell_emit_flag_putc(char c);
void shell_emit_flag_dec(uint64_t val);
void shell_emit_put_hex64(uint64_t value);
void shell_emit_variant_identity(void);
int run_arch_command(void);
int run_width_command(void);
void bound64_put_dec(uint64_t value);
void bound64_put_hex64(uint64_t value);
int run_bound64_command(void);
int run_exc_command(void);
int parse_size_dec(const char *s, size_t *out_val);
int run_sched_command(void);
int run_jobs_command(void);
int run_fg_command(const char *arg);
int run_bg_command(const char *arg);
int run_tasks_command(void);
int run_sleep_command(const char *arg);
int run_ring_command(void);
int run_usermode_command(void);
int run_blk_command(void);
int run_rfs_command(void);
int run_syscall_command(const char *arg);
int run_pf_command(void);
int str_equals(const char *a, const char *b);
int str_starts_with(const char *str, const char *prefix);
char to_lower_ascii(char c);
int str_contains(const char *haystack, const char *needle);
int str_contains_icase(const char *haystack, const char *needle);
int str_greater_ascii(const char *a, const char *b);
size_t str_len(const char *s);
void copy_str(char *dst, const char *src, size_t cap);
int wildcard_match(const char *pattern, const char *str);
int has_wildcard(const char *s);
int char_is_syntax(const char *s, size_t index);
void unquote_text(const char *src, char *dst, size_t cap);
int token_has_quoting(const char *tok);
void expand_globs_in_line(const char *src, char *dst, size_t dst_cap);
int is_var_char(char c);
int is_alias_char(char c);
int shell_unset_alias(const char *name);
int persist_aliases_to_vfs(void);
void expand_vars(const char *src, char *dst, size_t dst_cap);
void record_history(const char *cmd);
const char *next_token(const char *p, char *out_tok, size_t out_cap);
int strip_job_background(char *stage);
const char *next_chain_stage(const char *cursor, char *out_stage, size_t cap, enum chain_op *out_op);
void split_redirection(const char *stage, char *out_cmd, size_t cmd_cap, enum redirect_mode *out_mode, char *out_file, size_t file_cap);
void print_prompt(void);
void redraw_input_line(unsigned int prev_len, unsigned int prev_cursor);
void load_history_into_line(int idx);
void handle_tab_completion(void);
void print_hex_byte(uint8_t byte);
int print_pci_devices(void);
int print_disks(void);
int run_readtest(void);
int matches_filter(const struct vfs_file_info *info, enum entry_filter_mode mode);
int should_swap_entries(const struct vfs_file_info *a, const struct vfs_file_info *b, enum entry_sort_mode sort);
int parse_list_options(const char *arg, struct list_options *opts);
int run_ls(const char *arg);
int run_find(const char *arg);
int run_repeat(const char *arg);
int run_history(const char *arg);
int run_set(const char *arg);
int run_env(void);
int run_alias(const char *arg);
int run_unalias(const char *arg);
int run_source(const char *arg);
int run_stat(const char *arg);
int run_cat(const char *arg);
int run_write(const char *arg);
int run_append(const char *arg);
int run_truncate(const char *arg);
int run_rm(const char *arg);
int run_cp(const char *arg);
int run_mv(const char *arg);
int run_compress(const char *arg);
int run_decompress(const char *arg);
int run_mkdir(const char *arg);
int run_rmdir(const char *arg);
int run_cd(const char *arg);
int run_pwd(void);
int run_df(void);
int load_text_input(const char *path, char *buf, size_t cap, size_t *out_len);
void emit_text_line(const char *start, size_t len);
int run_grep(const char *arg);
int parse_line_count_args(const char *arg, size_t *out_count, char *out_path, size_t path_cap, const char *usage);
int run_head(const char *arg);
int run_tail(const char *arg);
int run_wc(const char *arg);
size_t collect_text_lines(const char *buf, size_t len, char lines[][SHELL_TEXT_LINE_MAX], size_t max_lines);
int run_sort(const char *arg);
int run_uniq(const char *arg);
void resolve_alias_stage(const char *stage, char *out_cmd, size_t cap);
int run_net(void);
int run_bus_command(void);
int run_time_command(void);
int run_status_command(void);
int run_dma_command(void);
int run_audit_command(void);
int run_ipc_command(void);
int run_sync_command(void);
int run_drv_command(void);
int run_coreinv_command(void);
int run_inv_command(void);
int run_con_command(void);
int run_type_command(void);
int run_term_command(void);
int run_klog_command(void);
void shell_suggest_commands(const char *cmd);
int run_store(const char *arg);
int run_app(const char *arg);
int dispatch_single_command(const char *cmd);
int dispatch_more_commands(const char *cmd);
int execute_single_command(const char *cmd);
int flush_redirected_output(enum redirect_mode mode, const char *target_file);
int execute_pipeline_stage(const char *stage_expr);

#endif
