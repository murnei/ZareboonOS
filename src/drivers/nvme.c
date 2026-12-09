#include "lib/stdint.h"
#include "drivers/nvme.h"

#define NVME_MEM    0x40000U
#define ASQ_ADDR    (NVME_MEM + 0x0000u)
#define ACQ_ADDR    (NVME_MEM + 0x1000u)
#define ISQ_ADDR    (NVME_MEM + 0x2000u)
#define ICQ_ADDR    (NVME_MEM + 0x3000u)
#define DATA_ADDR   (NVME_MEM + 0x4000u)
#define IDENT_ADDR  (NVME_MEM + 0x5000u)

#define Q_DEPTH     16

#define REG_CAP_LO  0x00
#define REG_CAP_HI  0x04
#define REG_INTMS   0x0C
#define REG_CC      0x14
#define REG_CSTS    0x1C
#define REG_AQA     0x24
#define REG_ASQ_LO  0x28
#define REG_ASQ_HI  0x2C
#define REG_ACQ_LO  0x30
#define REG_ACQ_HI  0x34

uint32_t nvme_last_status = 0;
uint32_t nvme_block_size  = 0;

static volatile uint32_t* regs = 0;
static bool     nvme_present = false;
static uint32_t db_stride    = 4;
static uint32_t blk_shift    = 0;

static uint16_t asq_tail = 0, acq_head = 0, isq_tail = 0, icq_head = 0;
static uint8_t  acq_phase = 1, icq_phase = 1;
static uint16_t next_cid = 1;

static inline uint32_t rd(uint32_t off)             { return regs[off / 4]; }
static inline void     wr(uint32_t off, uint32_t v) { regs[off / 4] = v; }

static inline void nv_outl(uint16_t port, uint32_t v) {
    __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(port));
}

static inline uint32_t nv_inl(uint16_t port) {
    uint32_t v;
    __asm__ volatile ("inl %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static uint32_t pci_read(int bus, int dev, int fn, int off) {
    nv_outl(0xCF8, 0x80000000u | ((uint32_t)bus << 16) | ((uint32_t)dev << 11) |
                   ((uint32_t)fn << 8) | ((uint32_t)off & 0xFC));
    return nv_inl(0xCFC);
}

static void pci_write(int bus, int dev, int fn, int off, uint32_t v) {
    nv_outl(0xCF8, 0x80000000u | ((uint32_t)bus << 16) | ((uint32_t)dev << 11) |
                   ((uint32_t)fn << 8) | ((uint32_t)off & 0xFC));
    nv_outl(0xCFC, v);
}

static bool find_nvme(int* pb, int* pd, int* pf) {
    for (int b = 0; b < 256; b++) {
        for (int d = 0; d < 32; d++) {
            if ((pci_read(b, d, 0, 0) & 0xFFFF) == 0xFFFF) continue;

            int nf = ((pci_read(b, d, 0, 0x0C) >> 16) & 0x80) ? 8 : 1;
            for (int f = 0; f < nf; f++) {
                if ((pci_read(b, d, f, 0) & 0xFFFF) == 0xFFFF) continue;

                if ((pci_read(b, d, f, 0x08) >> 8) == 0x010802) {
                    *pb = b; *pd = d; *pf = f;
                    return true;
                }
            }
        }
    }
    return false;
}

static void zero_mem(uint32_t addr, uint32_t bytes) {
    volatile uint32_t* p = (volatile uint32_t*)addr;
    for (uint32_t i = 0; i < bytes / 4; i++) p[i] = 0;
}

static void copy_from_dev(void* dst, uint32_t src, uint32_t n) {
    volatile uint8_t* d = (volatile uint8_t*)dst;
    volatile uint8_t* s = (volatile uint8_t*)src;
    for (uint32_t i = 0; i < n; i++) d[i] = s[i];
}

static void copy_to_dev(uint32_t dst, const void* src, uint32_t n) {
    volatile uint8_t* d = (volatile uint8_t*)dst;
    const uint8_t*    s = (const uint8_t*)src;
    for (uint32_t i = 0; i < n; i++) d[i] = s[i];
}

static bool wait_rdy(uint32_t want) {
    for (uint32_t t = 0; t < 20000000u; t++) {
        uint32_t csts = rd(REG_CSTS);
        if ((csts & 1) == want) return true;
        if (want && (csts & 2)) return false;
    }
    return false;
}

static bool submit(bool admin, uint32_t opcode, uint32_t nsid, uint32_t prp1,
                   uint32_t d10, uint32_t d11, uint32_t d12) {
    uint32_t qid = admin ? 0 : 1;

    volatile uint32_t* sq = (volatile uint32_t*)(admin ? ASQ_ADDR : ISQ_ADDR);
    volatile uint32_t* cq = (volatile uint32_t*)(admin ? ACQ_ADDR : ICQ_ADDR);
    uint16_t* tail  = admin ? &asq_tail  : &isq_tail;
    uint16_t* head  = admin ? &acq_head  : &icq_head;
    uint8_t*  phase = admin ? &acq_phase : &icq_phase;

    volatile uint32_t* e = sq + (uint32_t)(*tail) * 16;
    for (int i = 0; i < 16; i++) e[i] = 0;

    e[0]  = opcode | ((uint32_t)next_cid++ << 16);
    e[1]  = nsid;
    e[6]  = prp1;
    e[10] = d10;
    e[11] = d11;
    e[12] = d12;

    *tail = (uint16_t)((*tail + 1) % Q_DEPTH);
    __asm__ volatile ("" : : : "memory");
    wr(0x1000 + (2 * qid) * db_stride, *tail);

    volatile uint32_t* c = cq + (uint32_t)(*head) * 4;
    uint32_t t = 20000000u;
    while ((((c[3] >> 16) & 1) != *phase)) {
        if (--t == 0) {
            nvme_last_status = 0xFFFF;
            return false;
        }
    }

    uint32_t st = c[3] >> 17;

    (*head)++;
    if (*head == Q_DEPTH) { *head = 0; *phase ^= 1; }
    wr(0x1000 + (2 * qid + 1) * db_stride, *head);

    nvme_last_status = st;
    return st == 0;
}

int nvme_init(void) {
    nvme_present = false;

    int bus, dev, fn;
    if (!find_nvme(&bus, &dev, &fn)) return -1;

    uint32_t cmd = pci_read(bus, dev, fn, 0x04) & 0xFFFF;
    pci_write(bus, dev, fn, 0x04, cmd | 0x0406);

    uint32_t bar0 = pci_read(bus, dev, fn, 0x10);
    if (bar0 & 1) return -2;
    if (((bar0 >> 1) & 3) == 2) {
        if (pci_read(bus, dev, fn, 0x14) != 0) return -3;
    }
    uint32_t base = bar0 & 0xFFFFFFF0u;
    if (base == 0) return -4;

    regs = (volatile uint32_t*)base;

    uint32_t cap_lo = rd(REG_CAP_LO);
    uint32_t cap_hi = rd(REG_CAP_HI);

    db_stride = 4u << (cap_hi & 0xF);
    if (!((cap_hi >> 5) & 1)) return -5;
    if ((cap_lo & 0xFFFF) + 1 < Q_DEPTH) return -6;
    if (((cap_hi >> 16) & 0xF) != 0) return -7;

    wr(REG_CC, rd(REG_CC) & ~1u);
    if (!wait_rdy(0)) return -8;

    zero_mem(ASQ_ADDR,   4096);
    zero_mem(ACQ_ADDR,   4096);
    zero_mem(ISQ_ADDR,   4096);
    zero_mem(ICQ_ADDR,   4096);
    zero_mem(DATA_ADDR,  4096);
    zero_mem(IDENT_ADDR, 4096);

    asq_tail = acq_head = isq_tail = icq_head = 0;
    acq_phase = icq_phase = 1;
    next_cid = 1;

    wr(REG_AQA,    ((Q_DEPTH - 1) << 16) | (Q_DEPTH - 1));
    wr(REG_ASQ_LO, ASQ_ADDR);
    wr(REG_ASQ_HI, 0);
    wr(REG_ACQ_LO, ACQ_ADDR);
    wr(REG_ACQ_HI, 0);

    /* IOSQES=6 (64 Б), IOCQES=4 (16 Б), MPS=0 (4 КБ), CSS=0 (NVM), EN=1 */
    wr(REG_CC, (6u << 16) | (4u << 20) | 1u);
    if (!wait_rdy(1)) return -9;

    wr(REG_INTMS, 0xFFFFFFFFu);

    /* Create I/O Completion Queue (qid 1, polling) */
    if (!submit(true, 0x05, 0, ICQ_ADDR, ((Q_DEPTH - 1) << 16) | 1, 1, 0)) return -10;

    /* Create I/O Submission Queue (qid 1 -> CQ 1) */
    if (!submit(true, 0x01, 0, ISQ_ADDR, ((Q_DEPTH - 1) << 16) | 1, (1u << 16) | 1, 0)) return -11;

    /* Identify Namespace 1 */
    if (!submit(true, 0x06, 1, IDENT_ADDR, 0, 0, 0)) return -12;

    volatile uint8_t* idn = (volatile uint8_t*)IDENT_ADDR;
    uint32_t flbas = idn[26] & 0x0F;
    uint32_t lbaf  = *(volatile uint32_t*)(IDENT_ADDR + 128 + 4 * flbas);
    uint32_t lbads = (lbaf >> 16) & 0xFF;

    if (lbads != 9 && lbads != 12) return -13;

    nvme_block_size = 1u << lbads;
    blk_shift = lbads - 9;

    nvme_present = true;
    return 0;
}

bool nvme_read_sector(uint32_t lba, void* buffer) {
    if (!nvme_present) { nvme_last_status = 0xEE; return false; }

    uint32_t blk = lba >> blk_shift;
    uint32_t off = (lba & ((1u << blk_shift) - 1)) * 512;

    if (!submit(false, 0x02, 1, DATA_ADDR, blk, 0, 0)) return false;

    copy_from_dev(buffer, DATA_ADDR + off, 512);
    return true;
}

bool nvme_write_sector(uint32_t lba, const void* buffer) {
    if (!nvme_present) { nvme_last_status = 0xEE; return false; }

    uint32_t blk = lba >> blk_shift;
    uint32_t off = (lba & ((1u << blk_shift) - 1)) * 512;

    if (blk_shift != 0) {
        if (!submit(false, 0x02, 1, DATA_ADDR, blk, 0, 0)) return false;
    }

    copy_to_dev(DATA_ADDR + off, buffer, 512);

    if (!submit(false, 0x01, 1, DATA_ADDR, blk, 0, 0)) return false;

    uint32_t st = nvme_last_status;
    submit(false, 0x00, 1, 0, 0, 0, 0);   /* Flush */
    nvme_last_status = st;
    return true;
}
