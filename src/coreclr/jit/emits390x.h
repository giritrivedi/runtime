// Licensed to the .NET Foundation under one or more agreements.
// The .NET Foundation licenses this file to you under the MIT license.

#if defined(TARGET_S390X)

// This typedef defines the type that we use to hold encoded instructions.
//
typedef unsigned int code_t;

//emit routines

#define S390_RX_a(dst, opc, r1, x2, b2, d2)					\
{										\
	dst += emitOutputLong(dst, ((opc << 24) | ((r1) << 20) |		\
			     (x2 << 16) | ((b2) << 12) | ((d2) & 0xfff)));	\
}										\

#define S390_RR(dst, opc, r1, r2)						\
{										\
	 dst += emitOutputWord(dst, ((opc << 8) | (r1 << 4) | (r2)));		\
}										\

#define S390_RRE(dst, opc, r1, r2)						\
{										\
	dst += emitOutputLong (dst, ((opc << 16) | (r1 << 4) | r2));		\
}										\

#define S390_RSY_a(dst, opc, r1, r3, b2, d2)					\
{										\
	dst += emitOutputWord (dst, ((opc & 0xff00) | (r1) << 4 | (r3)));	\
	dst += emitOutputLong (dst, ((b2 << 28) | ((d2 & 0xfff) << 16)|		\
			      (((d2 & 0xff000) >> 12) << 8) | (opc &0xff)));	\
}										\
	
#define S390_RXY_a(dst, opc, r1, x2, b2, d2)					\
{										\
	dst += emitOutputWord (dst, ((opc & 0xff00) | (r1 << 4) | x2));		\
	dst += emitOutputLong (dst, ((b2 << 28) | ((d2 & 0xfff) << 16) |	\
			      (((d2 & 0xff000) >> 12) << 8) | (opc & 0xff)));	\
}										\

#define S390_RRF_a(dst, opc, r3, r1, r2)					\
{										\
	dst += emitOutputLong (dst, ((opc << 16) | (r3 << 12) |			\
			      (r1 << 4) | r2));					\
}										\

#define S390_RRF_2(dst, opc, r1, m3, r2)					\
{										\
	dst += emitOutputLong (dst, (opc << 16 | (m3 << 12) |   \
                (r1 << 4) | r2)); 			\
}										\

#define S390_RRF_4(dst, opc, r1, m3, r2, m4)					\
{										\
	dst += emitOutputLong (dst, (opc << 16 | (m3 << 12) | (m4 << 8) | (r1 << 4) | r2)); 			\
}										\

#define S390_RIL_a(dst, opc, r1, i2)						\
{										\
	dst += emitOutputWord (dst, (((opc >> 4) << 8) | (r1 << 4) |		\
			      (opc & 0xf)));					\
	dst += emitOutputLong (dst, i2);					\
}										\

#define S390_RIL_b(dst, opc, reg, offset)                                       \
{                                                                               \
    dst += emitOutputWord (dst, ((opc >> 4) << 8 | (reg) << 4 | (opc & 0xf)));  \
    dst += emitOutputLong (dst, offset);                                        \
}                                                                               \

#define S390_RI(dst, opc, reg, offset)                                          \
{                                                                               \
    dst += emitOutputLong (dst, ((opc >> 4) << 24 | (reg) << 20 |               \
                           (opc & 0x0f) << 16 | (offset & 0xffff)));           \
}                                                                               \

#define S390_RI_a(dst, opc, r1, i2)						\
{										\
	dst += emitOutputWord (dst, (((opc >> 4) << 8) | (r1 << 4) |		\
			      (opc & 0xf)));					\
	dst += emitOutputWord (dst, ((i2) & 0xffff));				\
}

#define S390_RI(dst, opc, r1, r2)						\
{										\
	dst += emitOutputLong (dst, ((opc >> 4) << 24 | (r1) << 20 | (opc & 0x0f) << 16 | (r2 & 0xffff)));		\
}										\

#define S390_RS_a(dst, opc, r1, r3, b2, d2)                    \
{                                       \
    dst += emitOutputLong(dst, ((opc << 24) | ((r1) << 20) |((r3) << 16) | ((b2) << 12) | ((d2) & 0xfff)));    \
}

// SS-a format: opc(8)|L(8)|B1(4)|D1(12)|B2(4)|D2(12) = 6 bytes total
#define S390_SS_a(dst, opc, l, b1, d1, b2, d2)                 \
{                                                               \
    dst += emitOutputWord(dst, (((opc) << 8) | ((l) & 0xff))); \
    dst += emitOutputLong(dst, ((((b1) & 0xf) << 28) |         \
                           (((d1) & 0xfff) << 16) |             \
                           (((b2) & 0xf)   << 12) |             \
                           ((d2) & 0xfff)));                     \
}

#define S390_VRR_c(dst, opc, v1, v2, v3, m6, m5, m4, rxb)              \
{                                                                       \
    dst += emitOutputWord(dst, (((opc >> 8) << 8) | ((v1 & 0xf) << 4) | (v2 & 0xf))); \
    dst += emitOutputLong(dst, (((v3 & 0xf) << 28) |                   \
                          ((m6 & 0xf) << 20) | ((m5 & 0xf) << 16) |    \
                          ((m4 & 0xf) << 12) | ((rxb & 0xf) << 8) |    \
                          (opc & 0xff)));                               \
}

#define S390_VRR_a(dst, opc, v1, v2, m4, m5, m3, rxb)                  \
{                                                                       \
    dst += emitOutputWord(dst, (((opc >> 8) << 8) | ((v1 & 0xf) << 4) | (v2 & 0xf))); \
    dst += emitOutputLong(dst, (((m4 & 0xf) << 20) | ((m5 & 0xf) << 16) |  \
                          ((m3 & 0xf) << 12) | ((rxb & 0xf) << 8) |    \
                          (opc & 0xff)));                               \
}

#define S390_VRX(dst, opc, v1, x2, b2, d2, m3, rxb)                    \
{                                                                       \
    dst += emitOutputWord(dst, (((opc >> 8) << 8) | ((v1 & 0xf) << 4) | (x2 & 0xf))); \
    dst += emitOutputLong(dst, (((b2 & 0xf) << 28) | (((d2) & 0xfff) << 16) | \
                          ((m3) << 12) | ((rxb) << 8) | (opc & 0xff))); \
}

#define S390_VRS_b(dst, opc, v1, r3, b2, d2, m4, rxb)                  \
{                                                                       \
    dst += emitOutputWord(dst, (((opc >> 8) << 8) | ((v1 & 0xf) << 4) | (r3 & 0xf))); \
    dst += emitOutputLong(dst, (((b2 & 0xf) << 28) | (((d2) & 0xfff) << 16) | \
                          ((m4) << 12) | ((rxb) << 8) | (opc & 0xff))); \
}

#define S390_VRS_c(dst, opc, r1, v3, b2, d2, m4, rxb)                  \
{                                                                       \
    dst += emitOutputWord(dst, (((opc >> 8) << 8) | ((r1 & 0xf) << 4) | (v3 & 0xf))); \
    dst += emitOutputLong(dst, (((b2 & 0xf) << 28) | (((d2) & 0xfff) << 16) | \
                          ((m4) << 12) | ((rxb) << 8) | (opc & 0xff))); \
}

/************************************************************************/
/*         Routines that compute the size of / encode instructions      */
/************************************************************************/

/************************************************************************/
/*             Debug-only routines to display instructions              */
/************************************************************************/

const char* emitVectorRegName(regNumber reg);
#ifdef DEBUG
#endif // DEBUG

#if defined(DEBUG) || defined(LATE_DISASM)
#endif // defined(DEBUG) || defined(LATE_DISASM)

void emitDispInsHelp(
    instrDesc* id, bool isNew, bool doffs, bool asmfm, unsigned offset, BYTE* pCode, size_t sz, insGroup* ig);
void emitDispLargeJmp(
    instrDesc* id, bool isNew, bool doffs, bool asmfm, unsigned offset, BYTE* pCode, size_t sz, insGroup* ig);
void emitDispComma();
void emitDispInst(instruction ins);
void emitDispImm(ssize_t imm, bool addComma, bool alwaysHex = false, bool isAddrOffset = false);
void emitDispElementIndex(const ssize_t imm, const bool addComma);
void emitDispImmOptsLSL(ssize_t imm, bool hasShift, unsigned shiftAmount);
void emitDispCond(insCond cond);
void emitDispFlags(insCflags flags);
void emitDispBarrier(insBarrier barrier);
void emitDispShiftOpts(insOpts opt);
void emitDispExtendOpts(insOpts opt);
void emitDispReg(regNumber reg, emitAttr attr, bool addComma);
void emitDispVectorReg(regNumber reg, insOpts opt, bool addComma);
void emitDispVectorRegIndex(regNumber reg, emitAttr elemsize, ssize_t index, bool addComma);
void emitDispVectorRegList(regNumber firstReg, unsigned listSize, insOpts opt, bool addComma);
void emitDispVectorElemList(regNumber firstReg, unsigned listSize, emitAttr elemsize, unsigned index, bool addComma);
void emitDispArrangement(insOpts opt);
void emitDispElemsize(emitAttr elemsize);
void emitDispShiftedReg(regNumber reg, insOpts opt, ssize_t imm, emitAttr attr);
void emitDispExtendReg(regNumber reg, insOpts opt, ssize_t imm);

/************************************************************************/
/*  Private members that deal with target-dependent instr. descriptors  */
/************************************************************************/

private:
instrDesc* emitNewInstrCallDir(int              argCnt,
                               VARSET_VALARG_TP GCvars,
                               regMaskTP        gcrefRegs,
                               regMaskTP        byrefRegs,
                               emitAttr         retSize
                                   MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(emitAttr secondRetSize));

instrDesc* emitNewInstrCallInd(int              argCnt,
                               ssize_t          disp,
                               VARSET_VALARG_TP GCvars,
                               regMaskTP        gcrefRegs,
                               regMaskTP        byrefRegs,
                               emitAttr         retSize
                                   MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(emitAttr secondRetSize));

/************************************************************************/
/*   enum to allow instruction optimisation to specify register order   */
/************************************************************************/

enum RegisterOrder
{
    eRO_none = 0,
    eRO_ascending,
    eRO_descending
};

/************************************************************************/
/*               Private helpers for instruction output                 */
/************************************************************************/

private:
bool     emitInsIsCompare(instruction ins);
bool     emitInsIsLoad(instruction ins);
bool     emitInsIsStore(instruction ins);
bool     emitInsIsLoadOrStore(instruction ins);
bool     emitInsIsVectorRightShift(instruction ins);
bool     emitInsIsVectorLong(instruction ins);
bool     emitInsIsVectorNarrow(instruction ins);
bool     emitInsIsVectorWide(instruction ins);
bool     emitInsDestIsOp2(instruction ins);
emitAttr emitInsTargetRegSize(instrDesc* id);
emitAttr emitInsLoadStoreSize(instrDesc* id);

emitter::code_t    emitInsCode(instruction ins, insFormat fmt);

// Generate code for a load or store operation and handle the case of contained GT_LEA op1 with [base + index<<scale +
// offset]
void emitInsLoadStoreOp(instruction ins, emitAttr attr, regNumber dataReg, GenTreeIndir* indir);

unsigned emitOutput_Instr(BYTE* dst, code_t code);

// Method to do check if mov is redundant with respect to the last instruction.
// If yes, the caller of this method can choose to omit current mov instruction.
static bool IsMovInstruction(instruction ins);
bool        IsRedundantMov(instruction ins, emitAttr size, regNumber dst, regNumber src, bool canSkip);

emitLclVarAddr* emitGetLclVarPairLclVar2(instrDesc* id)
{
    assert(id->idIsLclVarPair());
    if (id->idIsLargeCns())
    {
        return &(((instrDescLclVarPairCns*)id)->iiaLclVar2);
    }
    else
    {
        return &(((instrDescLclVarPair*)id)->iiaLclVar2);
    }
}

union bitMaskImm
{
    struct
    {
        unsigned immS : 6; // bits 0..5
        unsigned immR : 6; // bits 6..11
        unsigned immN : 1; // bits 12
    };
    unsigned immNRS; // concat N:R:S forming a 13-bit unsigned immediate
};

union floatImm8
{
    struct
    {
        unsigned immMant : 4; // bits 0..3
        unsigned immExp  : 3; // bits 4..6
        unsigned immSign : 1; // bits 7
    };
    unsigned immFPIVal; // concat Sign:Exp:Mant forming an 8-bit unsigned immediate
};

/************************************************************************
 *
 *  Convert between a double and its 'float 8-bit immediate' representation
 */

// Returns an encoding for the specified register used in the 'Rd' position
static code_t insEncodeReg_Rd(regNumber reg)
{
    return insEncodeReg_R<4, 0>(reg);
}

// Returns an encoding for the specified register used in the 'Rt' position
static code_t insEncodeReg_Rt(regNumber reg)
{
    return insEncodeReg_R<4, 0>(reg);
}

// Returns an encoding for the specified register used in the 'Rn' position
static code_t insEncodeReg_Rn(regNumber reg)
{
    return insEncodeReg_R<9, 5>(reg);
}

// Returns an encoding for the specified register used in the 'Rm' position
static code_t insEncodeReg_Rm(regNumber reg)
{
    return insEncodeReg_R<20, 16>(reg);
}

// Returns an encoding for the specified register used in the 'Ra' position
static code_t insEncodeReg_Ra(regNumber reg)
{
    return insEncodeReg_R<14, 10>(reg);
}

// Returns an encoding for the specified register used in the 'Vd' position
static code_t insEncodeReg_Vd(regNumber reg)
{
    return insEncodeReg_V<4, 0>(reg);
}

// Returns an encoding for the specified register used in the 'Vt' position
static code_t insEncodeReg_Vt(regNumber reg)
{
    return insEncodeReg_V<4, 0>(reg);
}

// Returns an encoding for the specified register used in the 'Vn' position
static code_t insEncodeReg_Vn(regNumber reg)
{
    return insEncodeReg_V<9, 5>(reg);
}

// Returns an encoding for the specified register used in the 'Vm' position
static code_t insEncodeReg_Vm(regNumber reg)
{
    return insEncodeReg_V<20, 16>(reg);
}

// Returns an encoding for the specified register used in the 'Va' position
static code_t insEncodeReg_Va(regNumber reg)
{
    return insEncodeReg_V<14, 10>(reg);
}

// Returns an encoding for the specified 'V' register used in 'hi' thru 'lo' position.
template <const size_t hi, const size_t lo>
static code_t insEncodeReg_V(regNumber reg)
{
    // lo <= hi < 32
    static_assert((hi >= lo) && (hi < sizeof(code_t) * BITS_PER_BYTE));
    assert(isVectorRegister(reg));
    code_t ureg = (code_t)reg - (code_t)REG_V0;

    constexpr size_t bits = hi - lo + 1;
    static_assert(bits <= 5);
    constexpr size_t mask = (1 << bits) - 1;
    return (ureg & mask) << lo;
}

// Returns an encoding for the specified 'R' register used in 'hi' thru 'lo' position.
template <const size_t hi, const size_t lo>
static code_t insEncodeReg_R(regNumber reg)
{
    // lo <= hi < 32
    static_assert((hi >= lo) && (hi < sizeof(code_t) * BITS_PER_BYTE));
    assert(isIntegerRegister(reg));
    code_t ureg = (code_t)reg;

    constexpr size_t bits = hi - lo + 1;
    static_assert(bits <= 5);
    constexpr size_t mask = (1 << bits) - 1;
    return (ureg & mask) << lo;
}

// Returns an encoding for the imm which represents the condition code.
static code_t insEncodeCond(insCond cond);
// Returns an encoding for the imm which represents the 'condition code'
//  with the lowest bit inverted (marked by invert(<cond>) in the architecture manual.
static code_t insEncodeInvertedCond(insCond cond);
// Returns an encoding for the imm which represents the flags.
static code_t insEncodeFlags(insCflags flags);
static code_t insEncodeShiftCount(ssize_t imm, emitAttr size);
static code_t insEncodeDatasize(emitAttr size);

static code_t insEncodeDatasizeLS(code_t code, emitAttr size);
static code_t insEncodeDatasizeVLS(code_t code, emitAttr size);
static code_t insEncodeDatasizeVPLS(code_t code, emitAttr size);
static code_t insEncodeDatasizeBF(code_t code, emitAttr size);
static code_t insEncodeVectorsize(emitAttr size);
static code_t insEncodeVectorIndex(emitAttr elemsize, ssize_t index);
static code_t insEncodeVectorIndex2(emitAttr elemsize, ssize_t index2);
static code_t insEncodeVectorIndexLMH(emitAttr elemsize, ssize_t index);
// Returns the encoding for a shift instruction, ready for insertion into an instruction.
static code_t insEncodeShiftImmediate(emitAttr size, bool isRightShift, ssize_t shiftAmount);
static code_t insEncodeElemsize(emitAttr size);
static code_t insEncodeFloatElemsize(emitAttr size);
static code_t insEncodeVLSElemsize(emitAttr size);
// Returns the encoding to apply a Shift Type on the Rm register
static code_t insEncodeShiftType(insOpts opt);
// Returns the encoding to apply a 12 bit left shift to the immediate
static code_t insEncodeShiftImm12(insOpts opt);
// Encodes an immediate value in consecutive bits from most significant position 'hi' to least significant
// position 'lo'.
template <const size_t hi, const size_t lo>
static code_t insEncodeUimm(size_t imm)
{
    // lo <= hi < 32
    static_assert((hi >= lo) && (hi < sizeof(code_t) * BITS_PER_BYTE));

    const size_t imm_bits = hi - lo + 1;
    static_assert(imm_bits < sizeof(code_t) * BITS_PER_BYTE);

    const size_t imm_max = 1 << imm_bits;
    assert(imm < imm_max);

    code_t result = static_cast<code_t>(imm << lo);
    assert((result >> lo) == imm);
    return result;
}

// Encodes an immediate value across two ranges of consecutive bits, splitting the bits of the immediate
// value between them. The bit ranges are from hi1-lo1, and hi2-lo2 where the second range is at a less
// significant position relative to the first.
template <const size_t hi1, const size_t lo1, const size_t hi2, const size_t lo2>
static code_t insEncodeSplitUimm(size_t imm)
{
    static_assert((hi1 >= lo1) && (lo1 > hi2) && (hi2 >= lo2));
    static_assert(hi1 < sizeof(code_t) * BITS_PER_BYTE);

    const size_t hi_bits = hi1 - lo1 + 1;
    const size_t lo_bits = hi2 - lo2 + 1;

    const size_t imm_max = 1 << (hi_bits + lo_bits);
    assert(imm < imm_max);

    const size_t hi_max = 1 << hi_bits;
    const size_t lo_max = 1 << lo_bits;

    size_t immhi = (imm >> lo_bits) & (hi_max - 1);
    size_t immlo = imm & (lo_max - 1);

    code_t result = insEncodeUimm<hi1, lo1>(immhi) | insEncodeUimm<hi2, lo2>(immlo);

    // Calculate and generate a mask for the number of bits between hi2-lo1, and assert that these bits
    // are not set in the result. Note if between_bits == 0 then the mask will always be 0 and this will
    // pass.
    size_t between_bits = lo1 - hi2 - 1;
    code_t between_mask = ((1 << between_bits) - 1) << (hi2 + 1);
    assert((result & between_mask) == 0);

    return result;
}

// Signed variant of insEncodeUimm, preserves the sign bit as the most significant bit of the immediate.
// The immediate will be encoded into a 32-bit integer where bits in the range [hi, lo] are equal to the
// bits of the signed immediate.
template <const size_t hi, const size_t lo>
static code_t insEncodeSimm(ssize_t imm)
{
    // lo <= hi < 32
    static_assert((hi >= lo) && (hi < sizeof(code_t) * BITS_PER_BYTE));

    constexpr size_t imm_bits = hi - lo + 1;
    static_assert(imm_bits < sizeof(code_t) * BITS_PER_BYTE);

    const ssize_t imm_max = 1 << (imm_bits - 1);
    const ssize_t imm_min = -imm_max;
    assert(imm_min <= imm && imm < imm_max);

    union
    {
        ssize_t simm;
        size_t  uimm;
    } conv;

    conv.simm     = imm;
    code_t result = conv.uimm & ((1 << imm_bits) - 1);

    return result << lo;
}

// Returns the encoding for unsigned immediate `imm` that is a multiple of `mul` with `bits` number of bits,
// for bit locations `hi-lo`.
template <const size_t hi, const size_t lo, const ssize_t mul>
static code_t insEncodeUimm_MultipleOf(ssize_t imm)
{

    constexpr size_t bits = hi - lo + 1;
    assert((isValidUimm_MultipleOf<bits, mul>(imm)));
    return insEncodeUimm<hi, lo>(imm / mul);
}

// Returns the encoding for signed immediate `imm` that is a multiple of `mul` with `bits` number of bits,
// for bit locations `hi-lo`.
template <const size_t hi, const size_t lo, const ssize_t mul>
static code_t insEncodeSimm_MultipleOf(ssize_t imm)
{
    constexpr size_t bits = hi - lo + 1;
    assert((isValidSimm_MultipleOf<bits, mul>(imm)));
    return insEncodeSimm<hi, lo>(imm / mul);
}

// Returns true if 'reg' represents an integer register.
static bool isIntegerRegister(regNumber reg)
{
    return (reg >= REG_INT_FIRST) && (reg <= REG_INT_LAST);
}

//  Returns true if reg encodes for REG_SP or REG_FP
static bool isStackRegister(regNumber reg)
{
    return (reg == REG_SP) || (reg == REG_FP);
} // ZR (R31) encodes the SP register

// Returns true if 'value' is a legal unsigned immediate with 'bits' number of bits.
template <const size_t bits>
static bool isValidUimm(ssize_t value)
{
    constexpr size_t max = (size_t)1 << bits;
    return (0 <= value) && (value < max);
}

// Returns true if 'value' is a legal unsigned immediate with 'bits' number of bits, starting from 1.
template <const size_t bits>
static bool isValidUimmFrom1(ssize_t value)
{
    return isValidUimm<bits>(value - 1);
}

// Returns true if 'value' is a legal unsigned multiple of 'mod' immediate with 'bits' number of bits.
template <const size_t bits, const size_t mod>
static bool isValidUimm_MultipleOf(ssize_t value)
{
    static_assert(mod != 0);
    return isValidUimm<bits>(value / mod) && (value % mod == 0);
}

// Returns true if 'value' is a legal signed immediate with 'bits' number of bits.
template <const size_t bits>
static bool isValidSimm(ssize_t value)
{
    constexpr size_t ssize_t_bits = sizeof(ssize_t) * BITS_PER_BYTE;
    static_assert(bits > 0);
    static_assert(bits <= ssize_t_bits);

    if constexpr (bits == ssize_t_bits)
    {
        return true;
    }
    else
    {
        constexpr size_t max = size_t{1} << (bits - 1);
        return (-static_cast<ssize_t>(max) <= value) && (value < static_cast<ssize_t>(max));
    }
}

// Returns true if 'value' is a legal signed multiple of 'mod' immediate with 'bits' number of bits.
template <const size_t bits, const ssize_t mod>
static bool isValidSimm_MultipleOf(ssize_t value)
{
    static_assert(mod != 0);
    return isValidSimm<bits>(value / mod) && (value % mod == 0);
}

//  For the given 'datasize' and 'elemsize' returns the insOpts that specifies the vector register arrangement
static insOpts optMakeArrangement(emitAttr datasize, emitAttr elemsize);
//    For the given 'datasize' and 'opt' returns true if it specifies a valid vector register arrangement
static bool isValidArrangement(emitAttr datasize, insOpts opt);

//  For the given 'arrangement' returns the 'datasize' specified by the vector register arrangement
static emitAttr optGetDatasize(insOpts arrangement);
//  For the given 'arrangement' returns the 'elemsize' specified by the vector register arrangement
static emitAttr optGetElemsize(insOpts arrangement);
//  For the given 'arrangement' returns the one with the element width that is double that of the 'arrangement' element.
static insOpts optWidenElemsizeArrangement(insOpts arrangement);
//  For the given 'datasize' returns the one that is double that of the 'datasize'.
static emitAttr widenDatasize(emitAttr datasize);
//  For the given 'srcArrangement' returns the "widen" 'dstArrangement' specifying the destination vector register
//  arrangement
//  of Long Pairwise instructions. Note that destination vector elements twice as long as the source vector elements.
static insOpts optWidenDstArrangement(insOpts srcArrangement);
//  For the given 'conversion' returns the 'dstsize' specified by the conversion option
static emitAttr optGetDstsize(insOpts conversion);
//  For the given 'conversion' returns the 'srcsize' specified by the conversion option
static emitAttr optGetSrcsize(insOpts conversion);
//    For the given 'datasize', 'elemsize' and 'index' returns true, if it specifies a valid 'index'
//    for an element of size 'elemsize' in a vector register of size 'datasize'
static bool isValidVectorIndex(emitAttr datasize, emitAttr elemsize, ssize_t index);
/************************************************************************/
/*           Public inline informational methods                        */
/************************************************************************/

public:
// true if this 'imm' can be encoded as a input operand to a mov instruction
static bool emitIns_valid_imm_for_mov(INT64 imm, emitAttr size);

// true if this 'imm' can be encoded as a input operand to a vector movi instruction
static bool emitIns_valid_imm_for_movi(INT64 imm, emitAttr size);

// true if this 'immDbl' can be encoded as a input operand to a fmov instruction
static bool emitIns_valid_imm_for_fmov(double immDbl);

// true if this 'imm' can be encoded as a input operand to an add instruction
static bool emitIns_valid_imm_for_add(INT64 imm, emitAttr size = EA_8BYTE);

// true if this 'imm' can be encoded as a input operand to a cmp instruction
static bool emitIns_valid_imm_for_cmp(INT64 imm, emitAttr size);

// true if this 'imm' can be encoded as a input operand to an alu instruction
static bool emitIns_valid_imm_for_alu(INT64 imm, emitAttr size);

// true if this 'imm' can be encoded as the offset in a ldr/str instruction
static bool emitIns_valid_imm_for_ldst_offset(INT64 imm, emitAttr size);
// true if an indexed load/store can encode this offset
static bool emitIns_valid_indexed_ldst(instruction ins, ssize_t offset, unsigned scale);
// lay displacement is a signed 20-bit immediate
static bool emitIns_valid_imm_for_lay(ssize_t imm);
// index register, or 0 when there is none
static unsigned s390xAddrIndex(instrDesc* id);

// true if this 'imm' can be encoded as the offset in an unscaled ldr/str instruction
static bool emitIns_valid_imm_for_unscaled_ldst_offset(INT64 imm);

// true if this 'imm' can be encoded as a input operand to a ccmp instruction
static bool emitIns_valid_imm_for_ccmp(INT64 imm);

// true if 'imm' can be encoded as an offset in a ldp/stp instruction
static bool canEncodeLoadOrStorePairOffset(INT64 imm, emitAttr size);

// true if 'imm' can use the left shifted by 12 bits encoding
static bool canEncodeWithShiftImmBy12(INT64 imm);

// true if 'imm' can be encoded using a 'bitmask immediate', also returns the encoding if wbBMI is non-null
static bool canEncodeBitMaskImm(INT64 imm, emitAttr size, emitter::bitMaskImm* wbBMI = nullptr);

// true if 'immDbl' can be encoded using a 'float immediate', also returns the encoding if wbFPI is non-null
static bool canEncodeFloatImm8(double immDbl, emitter::floatImm8* wbFPI = nullptr);

// Returns the number of bits used by the given 'size'.
inline static unsigned getBitWidth(emitAttr size)
{
    assert(size <= EA_8BYTE);
    return (unsigned)size * BITS_PER_BYTE;
}

// Returns true if the imm represents a valid bit shift or bit position for the given 'size' [0..31] or [0..63]
inline static unsigned isValidImmShift(ssize_t imm, emitAttr size)
{
    return (imm >= 0) && (imm < getBitWidth(size));
}

// Returns true if the 'shiftAmount' represents a valid shift for the given 'size'.
inline static unsigned isValidVectorShiftAmount(ssize_t shiftAmount, emitAttr size, bool rightShift)
{
    return (rightShift && (shiftAmount >= 1) && (shiftAmount <= getBitWidth(size))) ||
           ((shiftAmount >= 0) && (shiftAmount < getBitWidth(size)));
}

inline static bool isValidGeneralDatasize(emitAttr size)
{
    return (size == EA_8BYTE) || (size == EA_4BYTE);
}

inline static bool isValidScalarDatasize(emitAttr size)
{
    return (size == EA_8BYTE) || (size == EA_4BYTE);
}

inline static bool isValidScalableDatasize(emitAttr size)
{
    return ((size & EA_SCALABLE) == EA_SCALABLE);
}

inline static bool isValidVectorDatasize(emitAttr size)
{
    return (size == EA_16BYTE) || (size == EA_8BYTE);
}

inline static bool isValidGeneralLSDatasize(emitAttr size)
{
    return (size == EA_8BYTE) || (size == EA_4BYTE) || (size == EA_2BYTE) || (size == EA_1BYTE);
}

inline static bool isValidVectorLSDatasize(emitAttr size)
{
    return (size == EA_16BYTE) || (size == EA_8BYTE) || (size == EA_4BYTE) || (size == EA_2BYTE) || (size == EA_1BYTE);
}

inline static bool isValidVectorLSPDatasize(emitAttr size)
{
    return (size == EA_16BYTE) || (size == EA_8BYTE) || (size == EA_4BYTE);
}

inline static bool isValidVectorElemsize(emitAttr size)
{
    return (size == EA_8BYTE) || (size == EA_4BYTE) || (size == EA_2BYTE) || (size == EA_1BYTE);
}

inline static bool isValidVectorFcvtsize(emitAttr size)
{
    return (size == EA_8BYTE) || (size == EA_4BYTE) || (size == EA_2BYTE);
}

inline static bool isValidVectorElemsizeFloat(emitAttr size)
{
    return (size == EA_8BYTE) || (size == EA_4BYTE);
}

inline static bool isValidVectorElemsizeWidening(emitAttr size)
{
    return (size == EA_4BYTE) || (size == EA_2BYTE) || (size == EA_1BYTE);
}

inline static bool isScalableVectorSize(emitAttr size)
{
    return (size == EA_SCALABLE);
}

inline static bool isGeneralRegister(regNumber reg)
{
    return (reg >= REG_INT_FIRST) && (reg <= REG_INT_LAST);
} // Excludes REG_ZR

inline static bool isGeneralRegisterOrSP(regNumber reg)
{
    return isGeneralRegister(reg) || (reg == REG_SP);
} // Includes REG_SP, Excludes REG_ZR

inline static bool isVectorRegister(regNumber reg)
{
    return (reg >= REG_FP_FIRST && reg <= REG_FP_LAST);
}

inline static bool isLowVectorRegister(regNumber reg)
{
    return (reg >= FIRST_FP_ARGREG) && (reg <= LAST_FP_ARGREG);
}

inline static bool isFloatReg(regNumber reg)
{
    return isVectorRegister(reg);
}

inline static bool isHighVectorRegister(regNumber reg)
{
    return (reg >= REG_V16 && reg <= REG_V31);
}

inline static bool needsVectorEncoding(regNumber reg1, regNumber reg2)
{
    return isHighVectorRegister(reg1) || isHighVectorRegister(reg2);
}

static uint8_t calcRXB(regNumber v1, regNumber v2 = REG_V0,
                       regNumber v3 = REG_V0, regNumber v4 = REG_V0)
{
    uint8_t rxb = 0;
    if (((unsigned)v1 - (unsigned)REG_V0) >= 16) rxb |= 0x08;
    if (((unsigned)v2 - (unsigned)REG_V0) >= 16) rxb |= 0x04;
    if (((unsigned)v3 - (unsigned)REG_V0) >= 16) rxb |= 0x02;
    if (((unsigned)v4 - (unsigned)REG_V0) >= 16) rxb |= 0x01;
    return rxb;
}

inline static bool isEvenRegister(regNumber reg)
{
    if (isGeneralRegister(reg))
    {
        return ((reg - REG_INT_FIRST) % 2 == 0);
    }
    else if (isVectorRegister(reg))
    {
        return ((reg - REG_FP_FIRST) % 2) == 0;
    }
}

inline static bool insOptsNone(insOpts opt)
{
    return (opt == INS_OPTS_NONE);
}

inline static bool insOptsIndexed(insOpts opt)
{
    return (opt == INS_OPTS_PRE_INDEX) || (opt == INS_OPTS_POST_INDEX);
}

inline static bool insOptsPreIndex(insOpts opt)
{
    return (opt == INS_OPTS_PRE_INDEX);
}

inline static bool insOptsPostIndex(insOpts opt)
{
    return (opt == INS_OPTS_POST_INDEX);
}

inline static bool insOptsLSL12(insOpts opt) // special 12-bit shift only used for imm12
{
    return (opt == INS_OPTS_LSL12);
}

inline static bool insOptsAnyShift(insOpts opt)
{
    return ((opt >= INS_OPTS_LSL) && (opt <= INS_OPTS_ROR));
}

inline static bool insOptsAluShift(insOpts opt) // excludes ROR
{
    return ((opt >= INS_OPTS_LSL) && (opt <= INS_OPTS_ASR));
}

inline static bool insOptsVectorImmShift(insOpts opt)
{
    return ((opt == INS_OPTS_LSL) || (opt == INS_OPTS_MSL));
}

inline static bool insOptsLSL(insOpts opt)
{
    return (opt == INS_OPTS_LSL);
}

inline static bool insOptsLSR(insOpts opt)
{
    return (opt == INS_OPTS_LSR);
}

inline static bool insOptsASR(insOpts opt)
{
    return (opt == INS_OPTS_ASR);
}

inline static bool insOptsROR(insOpts opt)
{
    return (opt == INS_OPTS_ROR);
}

inline static bool insOptsAnyExtend(insOpts opt)
{
    return ((opt >= INS_OPTS_UXTB) && (opt <= INS_OPTS_SXTX));
}

inline static bool insOptsLSExtend(insOpts opt)
{
    return ((opt == INS_OPTS_NONE) || (opt == INS_OPTS_LSL) || (opt == INS_OPTS_UXTW) || (opt == INS_OPTS_SXTW) ||
            (opt == INS_OPTS_UXTX) || (opt == INS_OPTS_SXTX));
}

inline static bool insOpts64BitExtend(insOpts opt)
{
    return ((opt == INS_OPTS_UXTX) || (opt == INS_OPTS_SXTX));
}

inline static bool insOptsAnyArrangement(insOpts opt)
{
    return ((opt >= INS_OPTS_8B) && (opt <= INS_OPTS_2D));
}

inline static bool insOptsConvertFloatStepwise(insOpts opt)
{
    return (opt == INS_OPTS_H_TO_S || opt == INS_OPTS_S_TO_H || opt == INS_OPTS_D_TO_S || opt == INS_OPTS_S_TO_D);
}

inline static bool insOptsConvertFloatToFloat(insOpts opt)
{
    return ((opt >= INS_OPTS_S_TO_D) && (opt <= INS_OPTS_D_TO_H));
}

inline static bool insOptsConvertFloatToInt(insOpts opt)
{
    return ((opt >= INS_OPTS_S_TO_4BYTE) && (opt <= INS_OPTS_D_TO_8BYTE));
}

inline static bool insOptsConvertIntToFloat(insOpts opt)
{
    return ((opt >= INS_OPTS_4BYTE_TO_S) && (opt <= INS_OPTS_8BYTE_TO_D));
}

inline static bool insOptsScalable(insOpts opt)
{
    // `opt` is any of the scalable types.
    return ((opt == INS_OPTS_SCALABLE_B) || (opt == INS_OPTS_SCALABLE_H) || (opt == INS_OPTS_SCALABLE_S) ||
            (opt == INS_OPTS_SCALABLE_D) || (opt == INS_OPTS_SCALABLE_Q));
}

inline static bool insOptsScalableStandard(insOpts opt)
{
    // `opt` is any of the scalable types, except Quadword.
    return ((opt == INS_OPTS_SCALABLE_B) || (opt == INS_OPTS_SCALABLE_H) || (opt == INS_OPTS_SCALABLE_S) ||
            (opt == INS_OPTS_SCALABLE_D));
}

inline static bool insOptsScalableWords(insOpts opt)
{
    // `opt` is any of the word and above scalable types.
    return ((opt == INS_OPTS_SCALABLE_S) || (opt == INS_OPTS_SCALABLE_D));
}

inline static bool insOptsScalableWordsOrQuadwords(insOpts opt)
{
    // `opt` is any of the word, quadword and above scalable types.
    return (insOptsScalableWords(opt) || (opt == INS_OPTS_SCALABLE_Q));
}

inline static bool insOptsScalableDoubleWordsOrQuadword(insOpts opt)
{
    // `opt` is a double-word or quad-word.
    return ((opt == INS_OPTS_SCALABLE_D) || (opt == INS_OPTS_SCALABLE_Q));
}

inline static bool insOptsScalableAtLeastHalf(insOpts opt)
{
    // `opt` is any of the half and above scalable types.
    return ((opt == INS_OPTS_SCALABLE_H) || (opt == INS_OPTS_SCALABLE_S) || (opt == INS_OPTS_SCALABLE_D));
}

inline static bool insOptsScalableAtMaxHalf(insOpts opt)
{
    // `opt` is any of the standard half and below scalable types.
    return ((opt == INS_OPTS_SCALABLE_B) || (opt == INS_OPTS_SCALABLE_H));
}

inline static bool insOptsScalableFloat(insOpts opt)
{
    // `opt` is any of the scalable types that are valid for FP.
    return ((opt == INS_OPTS_SCALABLE_H) || (opt == INS_OPTS_SCALABLE_S) || (opt == INS_OPTS_SCALABLE_D));
}

inline static bool insOptsScalableWide(insOpts opt)
{
    // `opt` is any of the scalable types that are valid for widening to size D.
    return ((opt == INS_OPTS_SCALABLE_B) || (opt == INS_OPTS_SCALABLE_H) || (opt == INS_OPTS_SCALABLE_S));
}

inline static bool insOptsScalable32bitExtends(insOpts opt)
{
    return insOptsScalableSingleWord32bitExtends(opt) || insOptsScalableDoubleWord32bitExtends(opt);
}

inline static bool insOptsScalableSingleWord32bitExtends(insOpts opt)
{
    return (opt == INS_OPTS_SCALABLE_S_UXTW) || (opt == INS_OPTS_SCALABLE_S_SXTW);
}

inline static bool insOptsScalableDoubleWord32bitExtends(insOpts opt)
{
    return (opt == INS_OPTS_SCALABLE_D_UXTW) || (opt == INS_OPTS_SCALABLE_D_SXTW);
}

inline static bool insScalableOptsNone(insScalableOpts sopt)
{
    // `sopt` is used for instructions with no extra encoding variants.
    return sopt == INS_SCALABLE_OPTS_NONE;
}

inline static bool insScalableOptsWithPredicatePair(insScalableOpts sopt)
{
    // `sopt` denotes the instruction's predicate register should be encoded as a {<Pd1>.<T>, <Pd2>.<T>} pair.
    return sopt == INS_SCALABLE_OPTS_WITH_PREDICATE_PAIR;
}

inline static bool insScalableOptsWithVectorLength(insScalableOpts sopt)
{
    // `sopt` is any of the scalable types that are valid for use with instructions with a vector length specifier (vl).
    return ((sopt == INS_SCALABLE_OPTS_VL_2X) || (sopt == INS_SCALABLE_OPTS_VL_4X));
}

static bool isValidImmCond(ssize_t imm);
static bool isValidImmCondFlags(ssize_t imm);
static bool isValidImmCondFlagsImm5(ssize_t imm);
// Computes page "delta" between two addresses
inline static ssize_t computeRelPageAddr(size_t dstAddr, size_t srcAddr)
{
    return (dstAddr >> 12) - (srcAddr >> 12);
}

/************************************************************************/
/*                   Output target-independent instructions             */
/************************************************************************/

void emitIns_J(instruction ins, BasicBlock* dst, int instrCount = 0);

/************************************************************************/
/*           The public entry points to output instructions             */
/************************************************************************/

public:
void emitIns(instruction ins);

void emitIns_I(instruction ins, emitAttr attr, ssize_t imm);

void emitIns_R(instruction ins, emitAttr attr, regNumber reg, insOpts opt = INS_OPTS_NONE);

void emitIns_R_I(instruction     ins,
                 emitAttr        attr,
                 regNumber       reg,
                 ssize_t         imm,
                 insOpts         opt  = INS_OPTS_NONE,
                 insScalableOpts sopt = INS_SCALABLE_OPTS_NONE DEBUGARG(size_t targetHandle = 0)
                     DEBUGARG(GenTreeFlags gtFlags = GTF_EMPTY));

void emitIns_Mov(
    instruction ins, emitAttr attr, regNumber dstReg, regNumber srcReg, bool canSkip, insOpts opt = INS_OPTS_NONE);

void emitIns_R_R(instruction     ins,
                 emitAttr        attr,
                 regNumber       reg1,
                 regNumber       reg2,
                 insOpts         opt  = INS_OPTS_NONE,
                 insScalableOpts sopt = INS_SCALABLE_OPTS_NONE);

void emitIns_R_R(instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, insFlags flags)
{
    emitIns_R_R(ins, attr, reg1, reg2);
}

void emitIns_R_I_I(instruction ins,
                   emitAttr    attr,
                   regNumber   reg1,
                   ssize_t     imm1,
                   ssize_t     imm2,
                   insOpts opt = INS_OPTS_NONE DEBUGARG(size_t targetHandle = 0)
                       DEBUGARG(GenTreeFlags gtFlags = GTF_EMPTY));

void emitIns_R_R_I(instruction     ins,
                   emitAttr        attr,
                   regNumber       reg1,
                   regNumber       reg2,
                   ssize_t         imm,
                   insOpts         opt  = INS_OPTS_NONE,
                   insScalableOpts sopt = INS_SCALABLE_OPTS_NONE);

// Checks for a large immediate that needs a second instruction
void emitIns_R_R_Imm(instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, ssize_t imm);

void emitIns_R_R_R(instruction     ins,
                   emitAttr        attr,
                   regNumber       reg1,
                   regNumber       reg2,
                   regNumber       reg3,
                   insOpts         opt  = INS_OPTS_NONE,
                   insScalableOpts sopt = INS_SCALABLE_OPTS_NONE);

void emitIns_R_R_R_I(instruction     ins,
                     emitAttr        attr,
                     regNumber       reg1,
                     regNumber       reg2,
                     regNumber       reg3,
                     ssize_t         imm,
                     insOpts         opt      = INS_OPTS_NONE,
                     emitAttr        attrReg2 = EA_UNKNOWN,
                     insScalableOpts sopt     = INS_SCALABLE_OPTS_NONE);

void emitIns_R_R_I_I(
    instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, int imm1, int imm2, insOpts opt = INS_OPTS_NONE);

/*
*/

void emitIns_R_COND(instruction ins, emitAttr attr, regNumber reg, insCond cond);

void emitIns_BARR(instruction ins, insBarrier barrier);
void emitIns_C(instruction ins, emitAttr attr, CORINFO_FIELD_HANDLE fdlHnd, int offs);

// Emit SS-format instruction: opc(8)|L(8)|B1(4)|D1(12)|B2(4)|D2(12)
// Used for storage-to-storage operations like XC (zero memory by XOR-with-self).
// len: bytes to operate on (1..256), baseReg: base register, disp: 12-bit displacement.
void emitIns_SS(instruction ins, int len, regNumber baseReg1, int disp1, regNumber baseReg2, int disp2);

void emitIns_S(instruction ins, emitAttr attr, int varx, int offs);

void emitIns_S_R(instruction ins, emitAttr attr, regNumber ireg, int varx, int offs);

void emitIns_S_S_R_R(
    instruction ins, emitAttr attr, emitAttr attr2, regNumber ireg, regNumber ireg2, int varx, int offs);

void emitIns_R_S(instruction ins, emitAttr attr, regNumber ireg, int varx, int offs);

// RSY-format instruction: R1 (dst), R3 (src), B2 (baseReg / shiftReg), D2 (displacement / imm shift)
void emitIns_R_R_S(
    instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, int varx, int offs);

void emitIns_S_I(instruction ins, emitAttr attr, int varx, int offs, int val);

void emitIns_R_C(
    instruction ins, emitAttr attr, regNumber reg, regNumber tmpReg, CORINFO_FIELD_HANDLE fldHnd, int offs);

void emitIns_C_R(instruction ins, emitAttr attr, CORINFO_FIELD_HANDLE fldHnd, regNumber reg, int offs);

void emitIns_C_I(instruction ins, emitAttr attr, CORINFO_FIELD_HANDLE fdlHnd, ssize_t offs, ssize_t val);

void emitIns_R_L(instruction ins, emitAttr attr, BasicBlock* dst, regNumber reg);

void emitIns_R_D(instruction ins, emitAttr attr, unsigned offs, regNumber reg);

void emitIns_J_R(instruction ins, emitAttr attr, BasicBlock* dst, regNumber reg);
void emitIns_R_AR(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, int offs);

void emitIns_AR_R(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, int offs);

void emitIns_R_ARR(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, regNumber rg2, int disp);

void emitIns_ARR_R(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, regNumber rg2, int disp);

void emitIns_R_ARX(
    instruction ins, emitAttr attr, regNumber ireg, regNumber reg, regNumber rg2, unsigned mul, int disp);

enum EmitCallType
{
    EC_FUNC_TOKEN, // Direct call to a helper/static/nonvirtual/global method
    EC_INDIR_R,    // Indirect call via register
    EC_COUNT
};

void emitIns_Call(EmitCallType          callType,
                  CORINFO_METHOD_HANDLE methHnd,
                  INDEBUG_LDISASM_COMMA(CORINFO_SIG_INFO* sigInfo) // used to report call sites to the EE
                  void*            addr,
                  ssize_t          argSize,
                  emitAttr         retSize
                      MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(emitAttr secondRetSize),
                  VARSET_VALARG_TP ptrVars,
                  regMaskTP        gcrefRegs,
                  regMaskTP        byrefRegs,
                  const DebugInfo& di,
                  regNumber        ireg,
                  regNumber        xreg,
                  unsigned         xmul,
                  ssize_t          disp,
                  bool             isJump,
                  bool             noSafePoint = false);

BYTE*    emitOutputLJ(insGroup* ig, BYTE* dst, instrDesc* i);
unsigned emitOutputCall(insGroup* ig, BYTE* dst, instrDesc* i, code_t code);
BYTE*    emitOutputLoadLabel(BYTE* dst, BYTE* srcAddr, BYTE* dstAddr, instrDescJmp* id);
BYTE*    emitOutputShortBranch(BYTE* dst, instruction ins, insFormat fmt, ssize_t distVal, instrDescJmp* id);
BYTE*    emitOutputShortAddress(BYTE* dst, instruction ins, insFormat fmt, ssize_t distVal, regNumber reg);
BYTE*    emitOutputShortConstant(
       BYTE* dst, instruction ins, insFormat fmt, ssize_t distVal, regNumber reg, emitAttr opSize);
BYTE* emitOutputVectorConstant(
    BYTE* dst, ssize_t distVal, regNumber dstReg, regNumber addrReg, emitAttr opSize, emitAttr elemSize);

/*****************************************************************************
 *
 *  Given an instrDesc, return true if it's a conditional jump.
 */

inline bool emitIsCondJump(instrDesc* jmp)
{
    return ((jmp->idInsFmt() == IF_BI_0B) || (jmp->idInsFmt() == IF_BI_1A) || (jmp->idInsFmt() == IF_BI_1B) ||
            (jmp->idInsFmt() == IF_LARGEJMP));
}

/*****************************************************************************
 *
 *  Given a instrDesc, return true if it's an unconditional jump.
 */

inline bool emitIsUncondJump(instrDesc* jmp)
{
    return (jmp->idInsFmt() == IF_BI_0A);
}

/*****************************************************************************
 *
 *  Given a instrDesc, return true if it's a direct call.
 */

inline bool emitIsDirectCall(instrDesc* call)
{
    return (call->idInsFmt() == IF_BI_0C);
}

/*****************************************************************************
 *
 *  Given a instrDesc, return true if it's a load label instruction.
 */

inline bool emitIsLoadLabel(instrDesc* jmp)
{
    return ((jmp->idInsFmt() == IF_DI_1E) || // adr or arp
            (jmp->idInsFmt() == IF_LARGEADR));
}

/*****************************************************************************
 *
 *  Given a instrDesc, return true if it's a load constant instruction.
 */

inline bool emitIsLoadConstant(instrDesc* jmp)
{
    return ((jmp->idInsFmt() == IF_LS_1A) || // ldr
            (jmp->idInsFmt() == IF_LARGELDC));
}

//  The return value replaces REG_ZR with REG_SP
static regNumber encodingZRtoSP(regNumber reg)
{
    return (reg == REG_SP) ? REG_SP : reg; // TODO : Giri : This function can be renamed !!
} // ZR (R31) encodes the SP register

// Missing functions referenced in emits390x.cpp
bool emitInsMayWriteToGCReg(instrDesc* id);
bool emitInsWritesToLclVarStackLoc(instrDesc* id);
bool emitInsWritesToLclVarStackLocPair(instrDesc* id);
bool emitInsMayWriteMultipleRegs(instrDesc* id);
void getMemoryOperation(instrDesc* id, unsigned* pMemAccessKind, bool* pIsLocalAccess);
instrDesc* emitNewInstrLclVarPair(emitAttr attr, int varNum);
void emitRemoveLastInstruction();

#endif // TARGET_S390X
