#include "arch/x86/mm/paging_arch.h"

static inline void cpuid(uint32_t leaf, uint32_t subleaf, uint32_t *eax, uint32_t *ebx,
                         uint32_t *ecx, uint32_t *edx)
{
    __asm__ volatile("cpuid"
                     : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
                     : "a"(leaf), "c"(subleaf));
}

static inline uint64_t rdmsr(uint32_t msr)
{
    uint32_t low, high;
    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | (uint64_t)low;
}

uint64_t paging_arch_read_cr0(void)
{
    uint64_t val;
    __asm__ volatile("mov %%cr0, %0" : "=r"(val));
    return val;
}

uint64_t paging_arch_read_cr2(void)
{
    uint64_t val;
    __asm__ volatile("mov %%cr2, %0" : "=r"(val));
    return val;
}

uint64_t paging_arch_read_cr3(void)
{
    uint64_t val;
    __asm__ volatile("mov %%cr3, %0" : "=r"(val));
    return val;
}

uint64_t paging_arch_read_cr4(void)
{
    uint64_t val;
    __asm__ volatile("mov %%cr4, %0" : "=r"(val));
    return val;
}

uint64_t paging_arch_read_efer(void)
{
    return rdmsr(X86_MSR_EFER);
}

void paging_arch_query(paging_arch_info_t *info)
{
    if (!info)
    {
        return;
    }

    info->cr0 = paging_arch_read_cr0();
    info->cr2 = paging_arch_read_cr2();
    info->cr3 = paging_arch_read_cr3();
    info->cr4 = paging_arch_read_cr4();
    info->efer = paging_arch_read_efer();

    info->paging_enabled = (info->cr0 & X86_CR0_PG) != 0ULL;
    info->wp_enabled = (info->cr0 & X86_CR0_WP) != 0ULL;
    info->pae_enabled = (info->cr4 & X86_CR4_PAE) != 0ULL;
    info->pse_enabled = (info->cr4 & X86_CR4_PSE) != 0ULL;
    info->pge_enabled = (info->cr4 & X86_CR4_PGE) != 0ULL;
    info->la57_enabled = (info->cr4 & X86_CR4_LA57) != 0ULL;
    info->pcide_enabled = (info->cr4 & X86_CR4_PCIDE) != 0ULL;
    info->smep_enabled = (info->cr4 & X86_CR4_SMEP) != 0ULL;
    info->smap_enabled = (info->cr4 & X86_CR4_SMAP) != 0ULL;
    info->pke_enabled = (info->cr4 & X86_CR4_PKE) != 0ULL;
    info->nxe_enabled = (info->efer & X86_EFER_NXE) != 0ULL;

    info->paging_levels = info->la57_enabled ? 5U : 4U;

    /* CPUID leaf 0x01: PGE (EDX[13]), PSE (EDX[3]), PCID (ECX[17]) */
    uint32_t eax = 0, ebx = 0, ecx = 0, edx = 0;
    cpuid(0x01U, 0U, &eax, &ebx, &ecx, &edx);
    info->pge_supported = (edx & (1U << 13)) != 0U;
    info->pcid_supported = (ecx & (1U << 17)) != 0U;

    /* CPUID leaf 0x07, subleaf 0: SMEP (EBX[7]), SMAP (EBX[20]), LA57 (ECX[16]), PKE (ECX[3]) */
    uint32_t max_leaf = 0;
    cpuid(0x00U, 0U, &max_leaf, &ebx, &ecx, &edx);
    if (max_leaf >= 0x07U)
    {
        cpuid(0x07U, 0U, &eax, &ebx, &ecx, &edx);
        info->smep_supported = (ebx & (1U << 7)) != 0U;
        info->smap_supported = (ebx & (1U << 20)) != 0U;
        info->la57_supported = (ecx & (1U << 16)) != 0U;
        info->pke_supported = (ecx & (1U << 3)) != 0U;
    }
    else
    {
        info->smep_supported = false;
        info->smap_supported = false;
        info->la57_supported = false;
        info->pke_supported = false;
    }

    /* Extended CPUID leaves */
    uint32_t max_ext_leaf = 0;
    cpuid(0x80000000U, 0U, &max_ext_leaf, &ebx, &ecx, &edx);

    /* 2 MiB pages are always supported in x86_64 long mode */
    info->huge_2m_supported = true;

    if (max_ext_leaf >= 0x80000001U)
    {
        cpuid(0x80000001U, 0U, &eax, &ebx, &ecx, &edx);
        info->nx_supported = (edx & (1U << 20)) != 0U;
        info->huge_1g_supported = (edx & (1U << 26)) != 0U;
    }
    else
    {
        info->nx_supported = false;
        info->huge_1g_supported = false;
    }

    if (max_ext_leaf >= 0x80000008U)
    {
        cpuid(0x80000008U, 0U, &eax, &ebx, &ecx, &edx);
        info->phys_addr_bits = (uint8_t)(eax & 0xFFU);
        info->virt_addr_bits = (uint8_t)((eax >> 8) & 0xFFU);
    }
    else
    {
        info->phys_addr_bits = 36U;
        info->virt_addr_bits = 48U;
    }

    if (info->phys_addr_bits == 0U || info->phys_addr_bits > 52U)
    {
        info->phys_addr_bits = 40U;
    }
    if (info->virt_addr_bits == 0U || info->virt_addr_bits > 57U)
    {
        info->virt_addr_bits = info->la57_enabled ? 57U : 48U;
    }

    if (info->pcide_enabled)
    {
        info->cr3_pcid = (uint16_t)(info->cr3 & 0xFFFULL);
        info->cr3_root_phys = info->cr3 & 0x000FFFFFFFFFF000ULL;
    }
    else
    {
        info->cr3_pcid = 0U;
        info->cr3_root_phys = info->cr3 & 0x000FFFFFFFFFF000ULL;
    }
}

bool paging_arch_is_canonical(uint64_t virt, uint8_t virt_bits)
{
    if (virt_bits >= 64U)
    {
        return true;
    }
    uint64_t sign_bit = 1ULL << (virt_bits - 1U);
    uint64_t mask = ~(sign_bit - 1ULL);
    if ((virt & sign_bit) != 0ULL)
    {
        return (virt & mask) == mask;
    }
    return (virt & mask) == 0ULL;
}

uint64_t paging_arch_phys_mask(uint8_t phys_bits)
{
    if (phys_bits >= 52U)
    {
        return 0x000FFFFFFFFFF000ULL;
    }
    if (phys_bits <= 12U)
    {
        return 0ULL;
    }
    return ((1ULL << phys_bits) - 1ULL) & ~0xFFFULL;
}
