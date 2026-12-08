#ifndef ARCH_X86_MM_PAGING_ARCH_H
#define ARCH_X86_MM_PAGING_ARCH_H

#include <stdbool.h>
#include <stdint.h>

/* Control register bit definitions */
#define X86_CR0_WP   (1ULL << 16)
#define X86_CR0_PG   (1ULL << 31)

#define X86_CR4_PSE   (1ULL << 4)
#define X86_CR4_PAE   (1ULL << 5)
#define X86_CR4_PGE   (1ULL << 7)
#define X86_CR4_LA57  (1ULL << 12)
#define X86_CR4_PCIDE (1ULL << 17)
#define X86_CR4_SMEP  (1ULL << 20)
#define X86_CR4_SMAP  (1ULL << 21)
#define X86_CR4_PKE   (1ULL << 22)

#define X86_MSR_EFER 0xC0000080U
#define X86_EFER_LME (1ULL << 8)
#define X86_EFER_LMA (1ULL << 10)
#define X86_EFER_NXE (1ULL << 11)

typedef struct {
    uint64_t cr0;
    uint64_t cr2;
    uint64_t cr3;
    uint64_t cr4;
    uint64_t efer;

    bool paging_enabled;
    bool wp_enabled;
    bool pae_enabled;
    bool pse_enabled;
    bool pge_enabled;
    bool la57_enabled;
    bool pcide_enabled;
    bool smep_enabled;
    bool smap_enabled;
    bool pke_enabled;
    bool nxe_enabled;

    uint8_t paging_levels; /* 4 or 5 */
    uint8_t phys_addr_bits;
    uint8_t virt_addr_bits;

    bool nx_supported;
    bool huge_2m_supported;
    bool huge_1g_supported;
    bool pcid_supported;
    bool pge_supported;
    bool smep_supported;
    bool smap_supported;
    bool la57_supported;
    bool pke_supported;

    uint64_t cr3_root_phys;
    uint16_t cr3_pcid;
} paging_arch_info_t;

uint64_t paging_arch_read_cr0(void);
uint64_t paging_arch_read_cr2(void);
uint64_t paging_arch_read_cr3(void);
uint64_t paging_arch_read_cr4(void);
uint64_t paging_arch_read_efer(void);

void paging_arch_query(paging_arch_info_t *info);
bool paging_arch_is_canonical(uint64_t virt, uint8_t virt_bits);
uint64_t paging_arch_phys_mask(uint8_t phys_bits);

#endif /* ARCH_X86_MM_PAGING_ARCH_H */
