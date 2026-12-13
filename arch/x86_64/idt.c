#include "idt.h"
#include "gdt.h"
#include "tss.h"
#include "exception.h"
#include "pic.h"
#include "pit.h"
#include "../../drivers/input/ps2_keyboard.h"
#include "../../drivers/input/ps2_mouse.h"

static struct idt_entry idt_table[IDT_VECTOR_COUNT];
static struct idt_descriptor idt_ptr;

#define IDT_STUB_NOERR(vec) \
    __attribute__((interrupt)) static void idt_stub_##vec(struct interrupt_frame *frame) { \
        exception_dispatch((uint8_t)(vec), frame, 0); \
    }

#define IDT_STUB_ERR(vec) \
    __attribute__((interrupt)) static void idt_stub_##vec(struct interrupt_frame *frame, uint64_t error_code) { \
        exception_dispatch((uint8_t)(vec), frame, error_code); \
    }

#define IDT_STUB_IRQ(vec) \
    __attribute__((interrupt)) static void idt_stub_##vec(struct interrupt_frame *frame) { \
        (void)frame; \
        if ((vec) >= PIC1_VECTOR_OFFSET && (vec) <= (PIC2_VECTOR_OFFSET + 7U)) { \
            uint8_t irq = (uint8_t)((vec) - PIC1_VECTOR_OFFSET); \
            if ((vec) == PIT_VECTOR) { \
                pit_handle_interrupt(); \
                return; \
            } \
            if ((vec) == PS2_KEYBOARD_VECTOR) { \
                ps2_keyboard_handle_interrupt(); \
                return; \
            } \
            if ((vec) == PS2_MOUSE_VECTOR) { \
                ps2_mouse_handle_interrupt(); \
                return; \
            } \
            pic_send_eoi(irq); \
            return; \
        } \
    }

IDT_STUB_NOERR(0)
IDT_STUB_NOERR(1)
IDT_STUB_NOERR(2)
IDT_STUB_NOERR(3)
IDT_STUB_NOERR(4)
IDT_STUB_NOERR(5)
IDT_STUB_NOERR(6)
IDT_STUB_NOERR(7)
IDT_STUB_ERR(8)
IDT_STUB_NOERR(9)
IDT_STUB_ERR(10)
IDT_STUB_ERR(11)
IDT_STUB_ERR(12)
IDT_STUB_ERR(13)
void pf_fatal(struct interrupt_frame *frame, uint64_t error_code) {
    exception_dispatch((uint8_t)14, frame, error_code);
}

__attribute__((naked)) static void idt_stub_14(void) {
    __asm__ volatile(
        "cmpq $0, exception_probe_active(%%rip)\n\t"
        "jne 2f\n\t"
        "pushq %%rax\n\t"
        "pushq %%rbx\n\t"
        "pushq %%rcx\n\t"
        "pushq %%rdx\n\t"
        "pushq %%rsi\n\t"
        "pushq %%rdi\n\t"
        "pushq %%rbp\n\t"
        "pushq %%r8\n\t"
        "pushq %%r9\n\t"
        "pushq %%r10\n\t"
        "pushq %%r11\n\t"
        "pushq %%r12\n\t"
        "pushq %%r13\n\t"
        "pushq %%r14\n\t"
        "pushq %%r15\n\t"
        "cld\n\t"
        "leaq 128(%%rsp), %%rdi\n\t"
        "movq 120(%%rsp), %%rsi\n\t"
        "call pf_fatal\n\t"
        "1:\n\t"
        "hlt\n\t"
        "jmp 1b\n\t"
        "2:\n\t"
        "pushq %%rax\n\t"
        "movq exception_probe_resume_rip(%%rip), %%rax\n\t"
        "movq %%rax, 16(%%rsp)\n\t"
        "movl $1, exception_probe_failed(%%rip)\n\t"
        "movq %%cr2, %%rax\n\t"
        "movq %%rax, exception_probe_address(%%rip)\n\t"
        "popq %%rax\n\t"
        "addq $8, %%rsp\n\t"
        "iretq\n\t"
        :
        :
        : "memory");
}
IDT_STUB_NOERR(15)
IDT_STUB_NOERR(16)
IDT_STUB_ERR(17)
IDT_STUB_NOERR(18)
IDT_STUB_NOERR(19)
IDT_STUB_NOERR(20)
IDT_STUB_ERR(21)
IDT_STUB_NOERR(22)
IDT_STUB_NOERR(23)
IDT_STUB_NOERR(24)
IDT_STUB_NOERR(25)
IDT_STUB_NOERR(26)
IDT_STUB_NOERR(27)
IDT_STUB_NOERR(28)
IDT_STUB_NOERR(29)
IDT_STUB_NOERR(30)
IDT_STUB_NOERR(31)

IDT_STUB_IRQ(32)
IDT_STUB_IRQ(33)
IDT_STUB_IRQ(34)
IDT_STUB_IRQ(35)
IDT_STUB_IRQ(36)
IDT_STUB_IRQ(37)
IDT_STUB_IRQ(38)
IDT_STUB_IRQ(39)
IDT_STUB_IRQ(40)
IDT_STUB_IRQ(41)
IDT_STUB_IRQ(42)
IDT_STUB_IRQ(43)
IDT_STUB_IRQ(44)
IDT_STUB_IRQ(45)
IDT_STUB_IRQ(46)
IDT_STUB_IRQ(47)

#define IDT_STUB_UNUSED(vec) \
    __attribute__((interrupt)) static void idt_stub_##vec(struct interrupt_frame *frame) { \
        (void)frame; \
    }

IDT_STUB_UNUSED(48) IDT_STUB_UNUSED(49) IDT_STUB_UNUSED(50) IDT_STUB_UNUSED(51)
IDT_STUB_UNUSED(52) IDT_STUB_UNUSED(53) IDT_STUB_UNUSED(54) IDT_STUB_UNUSED(55)
IDT_STUB_UNUSED(56) IDT_STUB_UNUSED(57) IDT_STUB_UNUSED(58) IDT_STUB_UNUSED(59)
IDT_STUB_UNUSED(60) IDT_STUB_UNUSED(61) IDT_STUB_UNUSED(62) IDT_STUB_UNUSED(63)
IDT_STUB_UNUSED(64) IDT_STUB_UNUSED(65) IDT_STUB_UNUSED(66) IDT_STUB_UNUSED(67)
IDT_STUB_UNUSED(68) IDT_STUB_UNUSED(69) IDT_STUB_UNUSED(70) IDT_STUB_UNUSED(71)
IDT_STUB_UNUSED(72) IDT_STUB_UNUSED(73) IDT_STUB_UNUSED(74) IDT_STUB_UNUSED(75)
IDT_STUB_UNUSED(76) IDT_STUB_UNUSED(77) IDT_STUB_UNUSED(78) IDT_STUB_UNUSED(79)
IDT_STUB_UNUSED(80) IDT_STUB_UNUSED(81) IDT_STUB_UNUSED(82) IDT_STUB_UNUSED(83)
IDT_STUB_UNUSED(84) IDT_STUB_UNUSED(85) IDT_STUB_UNUSED(86) IDT_STUB_UNUSED(87)
IDT_STUB_UNUSED(88) IDT_STUB_UNUSED(89) IDT_STUB_UNUSED(90) IDT_STUB_UNUSED(91)
IDT_STUB_UNUSED(92) IDT_STUB_UNUSED(93) IDT_STUB_UNUSED(94) IDT_STUB_UNUSED(95)
IDT_STUB_UNUSED(96) IDT_STUB_UNUSED(97) IDT_STUB_UNUSED(98) IDT_STUB_UNUSED(99)
IDT_STUB_UNUSED(100) IDT_STUB_UNUSED(101) IDT_STUB_UNUSED(102) IDT_STUB_UNUSED(103)
IDT_STUB_UNUSED(104) IDT_STUB_UNUSED(105) IDT_STUB_UNUSED(106) IDT_STUB_UNUSED(107)
IDT_STUB_UNUSED(108) IDT_STUB_UNUSED(109) IDT_STUB_UNUSED(110) IDT_STUB_UNUSED(111)
IDT_STUB_UNUSED(112) IDT_STUB_UNUSED(113) IDT_STUB_UNUSED(114) IDT_STUB_UNUSED(115)
IDT_STUB_UNUSED(116) IDT_STUB_UNUSED(117) IDT_STUB_UNUSED(118) IDT_STUB_UNUSED(119)
IDT_STUB_UNUSED(120) IDT_STUB_UNUSED(121) IDT_STUB_UNUSED(122) IDT_STUB_UNUSED(123)
IDT_STUB_UNUSED(124) IDT_STUB_UNUSED(125) IDT_STUB_UNUSED(126) IDT_STUB_UNUSED(127)
IDT_STUB_UNUSED(128) IDT_STUB_UNUSED(129) IDT_STUB_UNUSED(130) IDT_STUB_UNUSED(131)
IDT_STUB_UNUSED(132) IDT_STUB_UNUSED(133) IDT_STUB_UNUSED(134) IDT_STUB_UNUSED(135)
IDT_STUB_UNUSED(136) IDT_STUB_UNUSED(137) IDT_STUB_UNUSED(138) IDT_STUB_UNUSED(139)
IDT_STUB_UNUSED(140) IDT_STUB_UNUSED(141) IDT_STUB_UNUSED(142) IDT_STUB_UNUSED(143)
IDT_STUB_UNUSED(144) IDT_STUB_UNUSED(145) IDT_STUB_UNUSED(146) IDT_STUB_UNUSED(147)
IDT_STUB_UNUSED(148) IDT_STUB_UNUSED(149) IDT_STUB_UNUSED(150) IDT_STUB_UNUSED(151)
IDT_STUB_UNUSED(152) IDT_STUB_UNUSED(153) IDT_STUB_UNUSED(154) IDT_STUB_UNUSED(155)
IDT_STUB_UNUSED(156) IDT_STUB_UNUSED(157) IDT_STUB_UNUSED(158) IDT_STUB_UNUSED(159)
IDT_STUB_UNUSED(160) IDT_STUB_UNUSED(161) IDT_STUB_UNUSED(162) IDT_STUB_UNUSED(163)
IDT_STUB_UNUSED(164) IDT_STUB_UNUSED(165) IDT_STUB_UNUSED(166) IDT_STUB_UNUSED(167)
IDT_STUB_UNUSED(168) IDT_STUB_UNUSED(169) IDT_STUB_UNUSED(170) IDT_STUB_UNUSED(171)
IDT_STUB_UNUSED(172) IDT_STUB_UNUSED(173) IDT_STUB_UNUSED(174) IDT_STUB_UNUSED(175)
IDT_STUB_UNUSED(176) IDT_STUB_UNUSED(177) IDT_STUB_UNUSED(178) IDT_STUB_UNUSED(179)
IDT_STUB_UNUSED(180) IDT_STUB_UNUSED(181) IDT_STUB_UNUSED(182) IDT_STUB_UNUSED(183)
IDT_STUB_UNUSED(184) IDT_STUB_UNUSED(185) IDT_STUB_UNUSED(186) IDT_STUB_UNUSED(187)
IDT_STUB_UNUSED(188) IDT_STUB_UNUSED(189) IDT_STUB_UNUSED(190) IDT_STUB_UNUSED(191)
IDT_STUB_UNUSED(192) IDT_STUB_UNUSED(193) IDT_STUB_UNUSED(194) IDT_STUB_UNUSED(195)
IDT_STUB_UNUSED(196) IDT_STUB_UNUSED(197) IDT_STUB_UNUSED(198) IDT_STUB_UNUSED(199)
IDT_STUB_UNUSED(200) IDT_STUB_UNUSED(201) IDT_STUB_UNUSED(202) IDT_STUB_UNUSED(203)
IDT_STUB_UNUSED(204) IDT_STUB_UNUSED(205) IDT_STUB_UNUSED(206) IDT_STUB_UNUSED(207)
IDT_STUB_UNUSED(208) IDT_STUB_UNUSED(209) IDT_STUB_UNUSED(210) IDT_STUB_UNUSED(211)
IDT_STUB_UNUSED(212) IDT_STUB_UNUSED(213) IDT_STUB_UNUSED(214) IDT_STUB_UNUSED(215)
IDT_STUB_UNUSED(216) IDT_STUB_UNUSED(217) IDT_STUB_UNUSED(218) IDT_STUB_UNUSED(219)
IDT_STUB_UNUSED(220) IDT_STUB_UNUSED(221) IDT_STUB_UNUSED(222) IDT_STUB_UNUSED(223)
IDT_STUB_UNUSED(224) IDT_STUB_UNUSED(225) IDT_STUB_UNUSED(226) IDT_STUB_UNUSED(227)
IDT_STUB_UNUSED(228) IDT_STUB_UNUSED(229) IDT_STUB_UNUSED(230) IDT_STUB_UNUSED(231)
IDT_STUB_UNUSED(232) IDT_STUB_UNUSED(233) IDT_STUB_UNUSED(234) IDT_STUB_UNUSED(235)
IDT_STUB_UNUSED(236) IDT_STUB_UNUSED(237) IDT_STUB_UNUSED(238) IDT_STUB_UNUSED(239)
IDT_STUB_UNUSED(240) IDT_STUB_UNUSED(241) IDT_STUB_UNUSED(242) IDT_STUB_UNUSED(243)
IDT_STUB_UNUSED(244) IDT_STUB_UNUSED(245) IDT_STUB_UNUSED(246) IDT_STUB_UNUSED(247)
IDT_STUB_UNUSED(248) IDT_STUB_UNUSED(249) IDT_STUB_UNUSED(250) IDT_STUB_UNUSED(251)
IDT_STUB_UNUSED(252) IDT_STUB_UNUSED(253) IDT_STUB_UNUSED(254) IDT_STUB_UNUSED(255)

static void *idt_handler_table[IDT_VECTOR_COUNT] = {
    (void *)idt_stub_0, (void *)idt_stub_1, (void *)idt_stub_2, (void *)idt_stub_3,
    (void *)idt_stub_4, (void *)idt_stub_5, (void *)idt_stub_6, (void *)idt_stub_7,
    (void *)idt_stub_8, (void *)idt_stub_9, (void *)idt_stub_10, (void *)idt_stub_11,
    (void *)idt_stub_12, (void *)idt_stub_13, (void *)idt_stub_14, (void *)idt_stub_15,
    (void *)idt_stub_16, (void *)idt_stub_17, (void *)idt_stub_18, (void *)idt_stub_19,
    (void *)idt_stub_20, (void *)idt_stub_21, (void *)idt_stub_22, (void *)idt_stub_23,
    (void *)idt_stub_24, (void *)idt_stub_25, (void *)idt_stub_26, (void *)idt_stub_27,
    (void *)idt_stub_28, (void *)idt_stub_29, (void *)idt_stub_30, (void *)idt_stub_31,
    (void *)idt_stub_32, (void *)idt_stub_33, (void *)idt_stub_34, (void *)idt_stub_35,
    (void *)idt_stub_36, (void *)idt_stub_37, (void *)idt_stub_38, (void *)idt_stub_39,
    (void *)idt_stub_40, (void *)idt_stub_41, (void *)idt_stub_42, (void *)idt_stub_43,
    (void *)idt_stub_44, (void *)idt_stub_45, (void *)idt_stub_46, (void *)idt_stub_47,
    (void *)idt_stub_48, (void *)idt_stub_49, (void *)idt_stub_50, (void *)idt_stub_51,
    (void *)idt_stub_52, (void *)idt_stub_53, (void *)idt_stub_54, (void *)idt_stub_55,
    (void *)idt_stub_56, (void *)idt_stub_57, (void *)idt_stub_58, (void *)idt_stub_59,
    (void *)idt_stub_60, (void *)idt_stub_61, (void *)idt_stub_62, (void *)idt_stub_63,
    (void *)idt_stub_64, (void *)idt_stub_65, (void *)idt_stub_66, (void *)idt_stub_67,
    (void *)idt_stub_68, (void *)idt_stub_69, (void *)idt_stub_70, (void *)idt_stub_71,
    (void *)idt_stub_72, (void *)idt_stub_73, (void *)idt_stub_74, (void *)idt_stub_75,
    (void *)idt_stub_76, (void *)idt_stub_77, (void *)idt_stub_78, (void *)idt_stub_79,
    (void *)idt_stub_80, (void *)idt_stub_81, (void *)idt_stub_82, (void *)idt_stub_83,
    (void *)idt_stub_84, (void *)idt_stub_85, (void *)idt_stub_86, (void *)idt_stub_87,
    (void *)idt_stub_88, (void *)idt_stub_89, (void *)idt_stub_90, (void *)idt_stub_91,
    (void *)idt_stub_92, (void *)idt_stub_93, (void *)idt_stub_94, (void *)idt_stub_95,
    (void *)idt_stub_96, (void *)idt_stub_97, (void *)idt_stub_98, (void *)idt_stub_99,
    (void *)idt_stub_100, (void *)idt_stub_101, (void *)idt_stub_102, (void *)idt_stub_103,
    (void *)idt_stub_104, (void *)idt_stub_105, (void *)idt_stub_106, (void *)idt_stub_107,
    (void *)idt_stub_108, (void *)idt_stub_109, (void *)idt_stub_110, (void *)idt_stub_111,
    (void *)idt_stub_112, (void *)idt_stub_113, (void *)idt_stub_114, (void *)idt_stub_115,
    (void *)idt_stub_116, (void *)idt_stub_117, (void *)idt_stub_118, (void *)idt_stub_119,
    (void *)idt_stub_120, (void *)idt_stub_121, (void *)idt_stub_122, (void *)idt_stub_123,
    (void *)idt_stub_124, (void *)idt_stub_125, (void *)idt_stub_126, (void *)idt_stub_127,
    (void *)idt_stub_128, (void *)idt_stub_129, (void *)idt_stub_130, (void *)idt_stub_131,
    (void *)idt_stub_132, (void *)idt_stub_133, (void *)idt_stub_134, (void *)idt_stub_135,
    (void *)idt_stub_136, (void *)idt_stub_137, (void *)idt_stub_138, (void *)idt_stub_139,
    (void *)idt_stub_140, (void *)idt_stub_141, (void *)idt_stub_142, (void *)idt_stub_143,
    (void *)idt_stub_144, (void *)idt_stub_145, (void *)idt_stub_146, (void *)idt_stub_147,
    (void *)idt_stub_148, (void *)idt_stub_149, (void *)idt_stub_150, (void *)idt_stub_151,
    (void *)idt_stub_152, (void *)idt_stub_153, (void *)idt_stub_154, (void *)idt_stub_155,
    (void *)idt_stub_156, (void *)idt_stub_157, (void *)idt_stub_158, (void *)idt_stub_159,
    (void *)idt_stub_160, (void *)idt_stub_161, (void *)idt_stub_162, (void *)idt_stub_163,
    (void *)idt_stub_164, (void *)idt_stub_165, (void *)idt_stub_166, (void *)idt_stub_167,
    (void *)idt_stub_168, (void *)idt_stub_169, (void *)idt_stub_170, (void *)idt_stub_171,
    (void *)idt_stub_172, (void *)idt_stub_173, (void *)idt_stub_174, (void *)idt_stub_175,
    (void *)idt_stub_176, (void *)idt_stub_177, (void *)idt_stub_178, (void *)idt_stub_179,
    (void *)idt_stub_180, (void *)idt_stub_181, (void *)idt_stub_182, (void *)idt_stub_183,
    (void *)idt_stub_184, (void *)idt_stub_185, (void *)idt_stub_186, (void *)idt_stub_187,
    (void *)idt_stub_188, (void *)idt_stub_189, (void *)idt_stub_190, (void *)idt_stub_191,
    (void *)idt_stub_192, (void *)idt_stub_193, (void *)idt_stub_194, (void *)idt_stub_195,
    (void *)idt_stub_196, (void *)idt_stub_197, (void *)idt_stub_198, (void *)idt_stub_199,
    (void *)idt_stub_200, (void *)idt_stub_201, (void *)idt_stub_202, (void *)idt_stub_203,
    (void *)idt_stub_204, (void *)idt_stub_205, (void *)idt_stub_206, (void *)idt_stub_207,
    (void *)idt_stub_208, (void *)idt_stub_209, (void *)idt_stub_210, (void *)idt_stub_211,
    (void *)idt_stub_212, (void *)idt_stub_213, (void *)idt_stub_214, (void *)idt_stub_215,
    (void *)idt_stub_216, (void *)idt_stub_217, (void *)idt_stub_218, (void *)idt_stub_219,
    (void *)idt_stub_220, (void *)idt_stub_221, (void *)idt_stub_222, (void *)idt_stub_223,
    (void *)idt_stub_224, (void *)idt_stub_225, (void *)idt_stub_226, (void *)idt_stub_227,
    (void *)idt_stub_228, (void *)idt_stub_229, (void *)idt_stub_230, (void *)idt_stub_231,
    (void *)idt_stub_232, (void *)idt_stub_233, (void *)idt_stub_234, (void *)idt_stub_235,
    (void *)idt_stub_236, (void *)idt_stub_237, (void *)idt_stub_238, (void *)idt_stub_239,
    (void *)idt_stub_240, (void *)idt_stub_241, (void *)idt_stub_242, (void *)idt_stub_243,
    (void *)idt_stub_244, (void *)idt_stub_245, (void *)idt_stub_246, (void *)idt_stub_247,
    (void *)idt_stub_248, (void *)idt_stub_249, (void *)idt_stub_250, (void *)idt_stub_251,
    (void *)idt_stub_252, (void *)idt_stub_253, (void *)idt_stub_254, (void *)idt_stub_255
};

void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector, uint8_t type_attr, uint8_t ist) {
    idt_table[vector].offset_low = (uint16_t)(handler & 0xFFFFU);
    idt_table[vector].selector = selector;
    idt_table[vector].ist = (uint8_t)(ist & 0x07U);
    idt_table[vector].type_attr = type_attr;
    idt_table[vector].offset_mid = (uint16_t)((handler >> 16) & 0xFFFFU);
    idt_table[vector].offset_high = (uint32_t)((handler >> 32) & 0xFFFFFFFFU);
    idt_table[vector].reserved = 0;
}

void idt_init(void) {
    tss_init();
    for (int i = 0; i < IDT_VECTOR_COUNT; i++) {
        uint8_t ist = 0;
        if (i == (int)EXC_DF) {
            ist = TSS_IST_DF;
        } else if (i == (int)EXC_NM) {
            ist = TSS_IST_NM;
        } else if (i == (int)EXC_MC) {
            ist = TSS_IST_MC;
        }
        idt_set_gate((uint8_t)i, (uint64_t)(uintptr_t)idt_handler_table[i],
                     GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, ist);
    }

    idt_ptr.limit = (uint16_t)(sizeof(idt_table) - 1);
    idt_ptr.base = (uint64_t)(uintptr_t)&idt_table[0];
    __asm__ volatile ("lidt %0" : : "m"(idt_ptr) : "memory");
}
