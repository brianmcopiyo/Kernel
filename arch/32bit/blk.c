#include "blk.h"
#include "priv.h"

static uint8_t blk32_media[BLK32_SECTOR_COUNT][BLK32_SECTOR_BYTES];
static struct blk32_request blk32_queue[BLK32_QUEUE_CAP];
static uint32_t blk32_qlen = 0;
static uint32_t blk32_dirty = 0;
static uint32_t blk32_last_status = BLK32_STATUS_OK;
static uint32_t blk32_reads = 0;
static uint32_t blk32_writes = 0;
static uint32_t blk32_flushes = 0;
static struct fs32_entry fs32_table[FS32_ENTRY_CAP];
static uint32_t fs32_used = 0;

static int blk32_name_eq(const char *a, const char *b) {
    uint32_t i = 0;
    if (!a || !b) {
        return 0;
    }
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static void blk32_name_copy(char *dst, const char *src) {
    uint32_t i = 0;
    if (!dst) {
        return;
    }
    if (src) {
        while (i + 1U < FS32_NAME_LEN && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static int blk32_priv_ok(void) {
    if (priv32_is_user()) {
        blk32_last_status = BLK32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

void blk32_init(void) {
    uint32_t s;
    uint32_t i;
    for (s = 0; s < BLK32_SECTOR_COUNT; s++) {
        for (i = 0; i < BLK32_SECTOR_BYTES; i++) {
            blk32_media[s][i] = 0;
        }
    }
    for (i = 0; i < BLK32_QUEUE_CAP; i++) {
        blk32_queue[i].op = 0;
        blk32_queue[i].state = BLK32_REQ_IDLE;
        blk32_queue[i].lba = 0;
        blk32_queue[i].count = 0;
        blk32_queue[i].status = BLK32_STATUS_OK;
    }
    blk32_qlen = 0;
    blk32_dirty = 0;
    blk32_last_status = BLK32_STATUS_OK;
    blk32_reads = 0;
    blk32_writes = 0;
    blk32_flushes = 0;
    fs32_init();
}

void fs32_init(void) {
    uint32_t i;
    uint32_t j;
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        fs32_table[i].used = 0;
        fs32_table[i].type = 0;
        fs32_table[i].size = 0;
        fs32_table[i].start_lba = 0;
        fs32_table[i].name[0] = '\0';
        for (j = 0; j < FS32_DATA_BYTES; j++) {
            fs32_table[i].data[j] = 0;
        }
    }
    fs32_used = 0;
}

uint32_t blk32_sector_count(void) {
    return BLK32_SECTOR_COUNT;
}

uint32_t blk32_sector_bytes(void) {
    return BLK32_SECTOR_BYTES;
}

uint32_t blk32_queue_depth(void) {
    return blk32_qlen;
}

uint32_t blk32_dirty_mask(void) {
    return blk32_dirty;
}

uint32_t blk32_status(void) {
    return blk32_last_status;
}

uint32_t blk32_read_count(void) {
    return blk32_reads;
}

uint32_t blk32_write_count(void) {
    return blk32_writes;
}

uint32_t blk32_flush_count(void) {
    return blk32_flushes;
}

int blk32_submit(uint8_t op, uint32_t lba, uint32_t count) {
    if (!blk32_priv_ok()) {
        return -1;
    }
    if (op != BLK32_OP_READ && op != BLK32_OP_WRITE && op != BLK32_OP_SYNC) {
        blk32_last_status = BLK32_STATUS_BADLBA;
        return -1;
    }
    if (count == 0U || lba >= BLK32_SECTOR_COUNT ||
        !variant_span32_ok(lba, count) || lba + count > BLK32_SECTOR_COUNT) {
        blk32_last_status = BLK32_STATUS_BADLBA;
        return -1;
    }
    if (blk32_qlen >= BLK32_QUEUE_CAP) {
        blk32_last_status = BLK32_STATUS_FULL;
        return -1;
    }
    blk32_queue[blk32_qlen].op = op;
    blk32_queue[blk32_qlen].state = BLK32_REQ_PENDING;
    blk32_queue[blk32_qlen].lba = lba;
    blk32_queue[blk32_qlen].count = count;
    blk32_queue[blk32_qlen].status = BLK32_STATUS_OK;
    blk32_qlen = blk32_qlen + 1U;
    blk32_last_status = BLK32_STATUS_OK;
    return 0;
}

int blk32_process(void) {
    uint32_t i;
    uint32_t s;
    uint32_t done = 0;
    for (i = 0; i < blk32_qlen; i++) {
        if (blk32_queue[i].state != BLK32_REQ_PENDING) {
            continue;
        }
        if (blk32_queue[i].op == BLK32_OP_READ) {
            blk32_reads = blk32_reads + blk32_queue[i].count;
            blk32_queue[i].state = BLK32_REQ_DONE;
            done = done + 1U;
        } else if (blk32_queue[i].op == BLK32_OP_WRITE) {
            for (s = 0; s < blk32_queue[i].count; s++) {
                blk32_dirty = blk32_dirty | (1U << (blk32_queue[i].lba + s));
                blk32_media[blk32_queue[i].lba + s][0] = 0xA5U;
            }
            blk32_writes = blk32_writes + blk32_queue[i].count;
            blk32_queue[i].state = BLK32_REQ_DONE;
            done = done + 1U;
        } else if (blk32_queue[i].op == BLK32_OP_SYNC) {
            blk32_dirty = 0;
            blk32_flushes = blk32_flushes + 1U;
            blk32_queue[i].state = BLK32_REQ_DONE;
            done = done + 1U;
        } else {
            blk32_queue[i].state = BLK32_REQ_ERROR;
            blk32_queue[i].status = BLK32_STATUS_BADLBA;
        }
    }
    blk32_last_status = BLK32_STATUS_OK;
    return (int)done;
}

int blk32_flush(void) {
    if (!blk32_priv_ok()) {
        return -1;
    }
    blk32_dirty = 0;
    blk32_flushes = blk32_flushes + 1U;
    blk32_last_status = BLK32_STATUS_OK;
    return 0;
}

const struct blk32_request *blk32_request(uint32_t index) {
    if (index >= BLK32_QUEUE_CAP) {
        return 0;
    }
    return &blk32_queue[index];
}

uint32_t fs32_entry_count(void) {
    return fs32_used;
}

int fs32_create(const char *name, uint8_t type) {
    uint32_t i;
    if (!blk32_priv_ok() || !name || !name[0] || type == 0U) {
        return -1;
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (fs32_table[i].used && blk32_name_eq(fs32_table[i].name, name)) {
            blk32_last_status = BLK32_STATUS_FULL;
            return -1;
        }
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (!fs32_table[i].used) {
            fs32_table[i].used = 1;
            fs32_table[i].type = type;
            fs32_table[i].size = 0;
            fs32_table[i].start_lba = i;
            blk32_name_copy(fs32_table[i].name, name);
            fs32_used = fs32_used + 1U;
            blk32_last_status = BLK32_STATUS_OK;
            return 0;
        }
    }
    blk32_last_status = BLK32_STATUS_FULL;
    return -1;
}

int fs32_write(const char *name, const uint8_t *data, uint32_t len) {
    uint32_t i;
    uint32_t n;
    if (!blk32_priv_ok() || !name || !data) {
        return -1;
    }
    if (len == 0U || len > FS32_DATA_BYTES) {
        blk32_last_status = BLK32_STATUS_BADLBA;
        return -1;
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (fs32_table[i].used && blk32_name_eq(fs32_table[i].name, name)) {
            for (n = 0; n < len; n++) {
                fs32_table[i].data[n] = data[n];
            }
            fs32_table[i].size = len;
            blk32_dirty = blk32_dirty | (1U << fs32_table[i].start_lba);
            blk32_last_status = BLK32_STATUS_OK;
            return 0;
        }
    }
    blk32_last_status = BLK32_STATUS_NOTFOUND;
    return -1;
}

int fs32_read(const char *name, uint8_t *out, uint32_t max_len, uint32_t *out_len) {
    uint32_t i;
    uint32_t n;
    uint32_t len;
    if (!name || !out || !out_len) {
        return -1;
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (fs32_table[i].used && blk32_name_eq(fs32_table[i].name, name)) {
            len = fs32_table[i].size;
            if (len > max_len) {
                len = max_len;
            }
            for (n = 0; n < len; n++) {
                out[n] = fs32_table[i].data[n];
            }
            *out_len = len;
            blk32_last_status = BLK32_STATUS_OK;
            return 0;
        }
    }
    blk32_last_status = BLK32_STATUS_NOTFOUND;
    return -1;
}

int fs32_stat(const char *name, struct fs32_entry *out) {
    uint32_t i;
    if (!name || !out) {
        return -1;
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (fs32_table[i].used && blk32_name_eq(fs32_table[i].name, name)) {
            *out = fs32_table[i];
            blk32_last_status = BLK32_STATUS_OK;
            return 0;
        }
    }
    blk32_last_status = BLK32_STATUS_NOTFOUND;
    return -1;
}

int fs32_remove(const char *name) {
    uint32_t i;
    uint32_t n;
    if (!blk32_priv_ok() || !name) {
        return -1;
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (fs32_table[i].used && blk32_name_eq(fs32_table[i].name, name)) {
            fs32_table[i].used = 0;
            fs32_table[i].size = 0;
            fs32_table[i].name[0] = '\0';
            for (n = 0; n < FS32_DATA_BYTES; n++) {
                fs32_table[i].data[n] = 0;
            }
            if (fs32_used > 0U) {
                fs32_used = fs32_used - 1U;
            }
            blk32_last_status = BLK32_STATUS_OK;
            return 0;
        }
    }
    blk32_last_status = BLK32_STATUS_NOTFOUND;
    return -1;
}

int fs32_list(uint32_t index, struct fs32_entry *out) {
    uint32_t i;
    uint32_t seen = 0;
    if (!out) {
        return -1;
    }
    for (i = 0; i < FS32_ENTRY_CAP; i++) {
        if (!fs32_table[i].used) {
            continue;
        }
        if (seen == index) {
            *out = fs32_table[i];
            return 0;
        }
        seen = seen + 1U;
    }
    return -1;
}

int blk32_self_test(void) {
    uint8_t buf[4];
    uint32_t got = 0;
    struct fs32_entry info;
    blk32_init();
    if (blk32_submit(BLK32_OP_WRITE, 0U, 1U) != 0) {
        return -1;
    }
    if (blk32_process() < 1 || blk32_dirty_mask() == 0U) {
        return -1;
    }
    if (fs32_create("a.txt", 1U) != 0) {
        return -1;
    }
    buf[0] = 1;
    buf[1] = 2;
    buf[2] = 3;
    buf[3] = 4;
    if (fs32_write("a.txt", buf, 4U) != 0) {
        return -1;
    }
    if (fs32_read("a.txt", buf, 4U, &got) != 0 || got != 4U || buf[0] != 1U) {
        return -1;
    }
    if (fs32_stat("a.txt", &info) != 0 || info.size != 4U) {
        return -1;
    }
    if (fs32_remove("a.txt") != 0 || fs32_entry_count() != 0U) {
        return -1;
    }
    if (blk32_flush() != 0 || blk32_dirty_mask() != 0U) {
        return -1;
    }
    return 0;
}
