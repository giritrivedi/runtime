// Licensed to the .NET Foundation under one or more agreements.
// The .NET Foundation licenses this file to you under the MIT license.

/*XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XX                                                                           XX
XX                                                                           XX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
*/

#include "jitpch.h"
#ifdef _MSC_VER
#pragma hdrstop
#endif

#if defined(TARGET_S390X)
/*****************************************************************************/
/*****************************************************************************/

#include "instr.h"
#include "emit.h"
#include "codegen.h"

/*****************************************************************************/

const instruction emitJumpKindInstructions[] = {
    INS_nop,

#define JMP_SMALL(en, rev, ins) INS_##ins,
#include "emitjmps.h"
};

const emitJumpKind emitReverseJumpKinds[] = {
    EJ_NONE,

#define JMP_SMALL(en, rev, ins) EJ_##rev,
#include "emitjmps.h"
};

/*****************************************************************************
 * Look up the instruction for a jump kind
 */

/*static*/ instruction emitter::emitJumpKindToIns(emitJumpKind jumpKind)
{
    assert((unsigned)jumpKind < ArrLen(emitJumpKindInstructions));
    return emitJumpKindInstructions[jumpKind];
}

/*****************************************************************************
 * Look up the jump kind for an instruction. It better be a conditional
 * branch instruction with a jump kind!
 */

/*static*/ emitJumpKind emitter::emitInsToJumpKind(instruction ins)
{
    for (unsigned i = 0; i < ArrLen(emitJumpKindInstructions); i++)
    {
        if (ins == emitJumpKindInstructions[i])
        {
            emitJumpKind ret = (emitJumpKind)i;
            assert(EJ_NONE < ret && ret < EJ_COUNT);
            return ret;
        }
    }
    unreached();
}

/*****************************************************************************
 * Reverse the conditional jump
 */

/*static*/ emitJumpKind emitter::emitReverseJumpKind(emitJumpKind jumpKind)
{
    assert(jumpKind < EJ_COUNT);
    return emitReverseJumpKinds[jumpKind];
}

/*****************************************************************************
 *
 *  Return the allocated size (in bytes) of the given instruction descriptor.
 */

size_t emitter::emitSizeOfInsDsc(instrDesc* id) const
{
    if (emitIsSmallInsDsc(id))
        return SMALL_IDSC_SIZE;

    if (id->idIsLargeCall())
        return sizeof(instrDescCGCA);

	//return sizeof(instrDesc);
    assert((unsigned)id->idInsFmt() < emitFmtCount);

    ID_OPS idOp      = (ID_OPS)emitFmtToOps[id->idInsFmt()];
    bool   isCallIns = (id->idIns() == INS_brasl) || (id->idIns() == INS_basr) || (id->idIns() == INS_bras);
    bool maybeCallIns = (id->idIns() == INS_j) || (id->idIns() == INS_br);

    switch (idOp)
    {
        case ID_OP_NONE:
            break;

        case ID_OP_JMP:
            return sizeof(instrDescJmp);

        case ID_OP_CALL:
            assert(isCallIns || maybeCallIns);
            if (id->idIsLargeCall())
            {
                /* Must be a "fat" call descriptor */
                return sizeof(instrDescCGCA);
            }
            else
            {
                assert(!id->idIsLargeDsp());
                assert(!id->idIsLargeCns());
                return sizeof(instrDesc);
            }
            break;

        default:
            NO_WAY("unexpected instruction descriptor format");
            break;
    }

    if (id->idIsLargeCns())
    {
        if (id->idIsLclVarPair())
        {
            return sizeof(instrDescLclVarPairCns);
        }
        else if (id->idIsLargeDsp())
        {
            return sizeof(instrDescCnsDsp);
        }
        else
        {
            return sizeof(instrDescCns);
        }
    }
    else
    {
        if (id->idIsLclVarPair())
        {
            return sizeof(instrDescLclVarPair);
        }
        else if (id->idIsLargeDsp())
        {
            return sizeof(instrDescDsp);
        }
        else
        {
#if FEATURE_LOOP_ALIGN
            if (id->idIns() == INS_align)
            {
                return sizeof(instrDescAlign);
            }
#endif
            return sizeof(instrDesc);
        }
    }
}

#ifdef DEBUG
/*****************************************************************************
 *
 *  The following is called for each recorded instruction -- use for debugging.
 */
void emitter::emitInsSanityCheck(instrDesc* id)
{
    //_ASSERTE(!"NYI");
    /* What instruction format have we got? */
}
#endif // DEBUG

bool emitter::emitInsMayWriteToGCReg(instrDesc* id)
{
    return false;
    //_ASSERTE(!"NYI");
}

bool emitter::emitInsWritesToLclVarStackLoc(instrDesc* id)
{
    return false;
    //_ASSERTE(!"NYI");
}

bool emitter::emitInsWritesToLclVarStackLocPair(instrDesc* id)
{
    return false;
    //_ASSERTE(!"NYI");
}

bool emitter::emitInsMayWriteMultipleRegs(instrDesc* id)
{
    _ASSERTE(!"NYI");
}

// Takes an instrDesc 'id' and uses the instruction 'ins' to determine the
// size of the target register that is written or read by the instruction.
// Note that even if EA_4BYTE is returned a load instruction will still
// always zero the upper 4 bytes of the target register.
// This method is required so that we can distinguish between loads that are
// sign-extending as they can have two different sizes for their target register.
// Additionally for instructions like 'ldr' and 'str' these can load/store
// either 4 byte or 8 bytes to/from the target register.
// By convention the small unsigned load instructions are considered to write
// a 4 byte sized target register, though since these also zero the upper 4 bytes
// they could equally be considered to write the unsigned value to full 8 byte register.
//
emitAttr emitter::emitInsTargetRegSize(instrDesc* id)
{
    _ASSERTE(!"NYI");
}

// Takes an instrDesc and uses the instruction to determine the 'size' of the
// data that is loaded from memory.
//
emitAttr emitter::emitInsLoadStoreSize(instrDesc* id)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************/

// clang-format off
static const char * const  xRegNames[] =
{
    #define REGDEF(name, rnum, mask, xname) xname,
    #include "register.h"
};


static const char * const  wRegNames[] =
{
    #define REGDEF(name, rnum, mask, xname) xname,
    #include "register.h"
};

static const char * const  vRegNames[] =
{
    "v0",  "v1",  "v2",  "v3",  "v4",
    "v5",  "v6",  "v7",  "v8",  "v9",
    "v10", "v11", "v12", "v13", "v14",
    "v15", "v16", "v17", "v18", "v19",
    "v20", "v21", "v22", "v23", "v24",
    "v25", "v26", "v27", "v28", "v29",
    "v30", "v31"
};

static const char * const  qRegNames[] =
{
    "q0",  "q1",  "q2",  "q3",  "q4",
    "q5",  "q6",  "q7",  "q8",  "q9",
    "q10", "q11", "q12", "q13", "q14",
    "q15", "q16", "q17", "q18", "q19",
    "q20", "q21", "q22", "q23", "q24",
    "q25", "q26", "q27", "q28", "q29",
    "q30", "q31"
};

static const char * const  hRegNames[] =
{
    "h0",  "h1",  "h2",  "h3",  "h4",
    "h5",  "h6",  "h7",  "h8",  "h9",
    "h10", "h11", "h12", "h13", "h14",
    "h15", "h16", "h17", "h18", "h19",
    "h20", "h21", "h22", "h23", "h24",
    "h25", "h26", "h27", "h28", "h29",
    "h30", "h31"
};
static const char * const  bRegNames[] =
{
    "b0",  "b1",  "b2",  "b3",  "b4",
    "b5",  "b6",  "b7",  "b8",  "b9",
    "b10", "b11", "b12", "b13", "b14",
    "b15", "b16", "b17", "b18", "b19",
    "b20", "b21", "b22", "b23", "b24",
    "b25", "b26", "b27", "b28", "b29",
    "b30", "b31"
};

// clang-format on

//------------------------------------------------------------------------
// emitRegName: Returns a general-purpose register name or SIMD and floating-point scalar register name.
//
// Arguments:
//    reg - A general-purpose register or SIMD and floating-point register.
//    size - A register size.
//    varName - unused parameter.
//
// Return value:
//    A string that represents a general-purpose register name or SIMD and floating-point scalar register name.
//
const char* emitter::emitRegName(regNumber reg, emitAttr size, bool varName) const
{
    assert(reg < REG_COUNT);

    const char* rn = nullptr;

    if (size == EA_8BYTE)
    {
        rn = xRegNames[reg];
    }
    else if (size == EA_4BYTE)
    {
        rn = wRegNames[reg];
    }
    else if (isVectorRegister(reg))
    {
        if (size == EA_16BYTE)
        {
            rn = qRegNames[reg - REG_V0];
        }
        else if (size == EA_2BYTE)
        {
            rn = hRegNames[reg - REG_V0];
        }
        else if (size == EA_1BYTE)
        {
            rn = bRegNames[reg - REG_V0];
        }
    }
#if defined(TARGET_S390X)
    else if (size == EA_1BYTE || size == EA_2BYTE)
    {
        // s390x GPRs (r0-r15) have no byte/halfword sub-register name variants.
        // The sub-word operand width is encoded in instruction mnemonic
        // (e.g. llgcr=zero-extend byte, llghr=zero-extend halfword)
        // dispIns passes id->idOpSize() which records the source operand width
        // For Display Helper the register name is always the full 64-bit form.
        rn = xRegNames[reg];
    }
#endif // TARGET_S390X

    assert(rn != nullptr);

    return rn;
}

//------------------------------------------------------------------------
// emitVectorRegName: Returns a SIMD vector register name.
//
// Arguments:
//    reg - A SIMD and floating-point register.
//
// Return value:
//    A string  that represents a SIMD vector register name.
//
const char* emitter::emitVectorRegName(regNumber reg)
{
    _ASSERTE(!"NYI");
}

#define LD  1
#define ST  2
#define CMP 4
#define RSH 8
#define WID 16
#define LNG 32
#define NRW 64
#define WR2 128 // writes operand 2 instead of 1

// clang-format off
/*static*/ const BYTE CodeGenInterface::instInfo[] =
{
     #define INST(id, nm, info, e1) info,
    #include "instrs.h"
};
// clang-format on

//------------------------------------------------------------------------
// emitInsIsCompare: Returns true if the instruction is some kind of compare or test instruction.
//
bool emitter::emitInsIsCompare(instruction ins)
{
    _ASSERTE(!"NYI");
}

//------------------------------------------------------------------------
// emitInsIsLoad: Returns true if the instruction is some kind of load instruction.
//
bool emitter::emitInsIsLoad(instruction ins)
{
    _ASSERTE(!"NYI");
}

//------------------------------------------------------------------------
// emitInsIsStore: Returns true if the instruction is some kind of store instruction.
//
bool emitter::emitInsIsStore(instruction ins)
{
    _ASSERTE(!"NYI");
}

//------------------------------------------------------------------------
// emitInsIsLoadOrStore: Returns true if the instruction is some kind of load or store instruction.
//
bool emitter::emitInsIsLoadOrStore(instruction ins)
{
    _ASSERTE(!"NYI");
}

bool emitter::emitInsIsVectorRightShift(instruction ins)
{
    _ASSERTE(!"NYI");
}
bool emitter::emitInsIsVectorLong(instruction ins)
{
    _ASSERTE(!"NYI");
}
bool emitter::emitInsIsVectorNarrow(instruction ins)
{
    _ASSERTE(!"NYI");
}

//------------------------------------------------------------------------
// emitInsIsVectorWide: Returns true if the element width of the destination register and the first source operand of
// the instruction is double that of the second source operand. Indicated by the suffix W.
//
bool emitter::emitInsIsVectorWide(instruction ins)
{
 //   _ASSERTE(!"NYI");
    if (ins < ArrLen(CodeGenInterface::instInfo))
        return (CodeGenInterface::instInfo[ins] & WID) != 0;
    else
        return false;
}

//------------------------------------------------------------------------
// emitInsDestIsOp2: Returns true if the instruction is one of the special
// cases that has its destination register as the second register operand
// instead of the first.
//
bool emitter::emitInsDestIsOp2(instruction ins)
{
    _ASSERTE(!"NYI");
}

#undef LD
#undef ST
#undef CMP
#undef RHS
#undef WID
#undef LNG
#undef NRW
#undef WR2

/*****************************************************************************
 *
 *  Returns the specific encoding of the given CPU instruction and format
 */

emitter::code_t emitter::emitInsCode(instruction ins, insFormat fmt)
{
    code_t code = BAD_CODE;
    // clang-format off
    const static code_t insCode[] =
    {
        #define INST(id, nm, info, e1) e1,
        #include "instrs.h"
    };
    code = insCode[ins];
    assert((code != BAD_CODE));

    return code;
}

// true if this 'imm' can be encoded as a input operand to a mov instruction
/*static*/ bool emitter::emitIns_valid_imm_for_mov(INT64 imm, emitAttr size)
{
//    // Check for "MOV (wide immediate)".
//    if (canEncodeHalfwordImm(imm, size))
//        return true;
//
//    // Next try the ones-complement form of 'halfword immediate' imm(i16,hw),
//    // namely "MOV (inverted wide immediate)".
//    ssize_t notOfImm = NOT_helper(imm, getBitWidth(size));
//    if (canEncodeHalfwordImm(notOfImm, size))
//        return true;

    // Finally try "MOV (bitmask immediate)" imm(N,r,s)
    if (canEncodeBitMaskImm(imm, size))
        return true;

    return false;
}

// true if this 'imm' can be encoded as a input operand to a vector movi instruction
/*static*/ bool emitter::emitIns_valid_imm_for_movi(INT64 imm, emitAttr elemsize)
{
    _ASSERTE(!"NYI");
}

// true if this 'imm' can be encoded as a input operand to a fmov instruction
/*static*/ bool emitter::emitIns_valid_imm_for_fmov(double immDbl)
{
    if (canEncodeFloatImm8(immDbl))
        return true;

    return false;
}

// true if this 'imm' can be encoded as a input operand to an add instruction
/*static*/ bool emitter::emitIns_valid_imm_for_add(INT64 imm, emitAttr size)
{
   // _ASSERTE(!"NYI");
//#if 0
    if (unsigned_abs(imm) <= 0x0fff)
        return true;
    else if (canEncodeWithShiftImmBy12(imm)) // Try the shifted by 12 encoding
        return true;

    return false;
//#endif
}

// true if this 'imm' can be encoded as a input operand to an non-add/sub alu instruction
/*static*/ bool emitter::emitIns_valid_imm_for_cmp(INT64 imm, emitAttr size)
{
    //_ASSERTE(!"NYI");
//#if 0
    return emitIns_valid_imm_for_add(imm, size);
//#endif
}

// true if this 'imm' can be encoded as a input operand to an non-add/sub alu instruction
/*static*/ bool emitter::emitIns_valid_imm_for_alu(INT64 imm, emitAttr size)
{
    _ASSERTE(!"NYI");
}

// true if this 'imm' can be encoded as the offset in an unscaled ldr/str instruction
/*static*/ bool emitter::emitIns_valid_imm_for_unscaled_ldst_offset(INT64 imm)
{
    _ASSERTE(!"NYI");
}

// true if this 'imm' can be encoded as the offset in a ldr/str instruction
/*static*/ bool emitter::emitIns_valid_imm_for_ldst_offset(INT64 imm, emitAttr attr)
{
    (void)attr;
    return isValidSimm<20>(imm);
}

// l/st/stc/sth take a 12-bit offset. The RXY loads and stores below take 20 bits.
/*static*/ bool emitter::emitIns_valid_indexed_ldst(instruction ins, ssize_t offset, unsigned scale)
{
    if (scale > 1)
        return false;

    switch (ins)
    {
        case INS_l:
        case INS_st:
        case INS_stc:
        case INS_sth:
            return isValidUimm<12>(offset);
        case INS_lg:
        case INS_stg:
        case INS_llgc:
        case INS_llgh:
        case INS_lgb:
        case INS_lgh:
        case INS_ley:
        case INS_ldy:
        case INS_stey:
        case INS_stdy:
            return isValidSimm<20>(offset);
        default:
            return false;
    }
}

// lay displacement is a signed 20-bit immediate.
/*static*/ bool emitter::emitIns_valid_imm_for_lay(ssize_t imm)
{
    return isValidSimm<20>(imm);
}

// Index register, or 0 when the instruction has none.
/*static*/ unsigned emitter::s390xAddrIndex(instrDesc* id)
{
    if (id->idIsSmallDsc())
        return 0;

    regNumber index = id->idReg3();
    // An unset index is r0. The hardware reads that as no index.
    if (index == REG_R0)
        return 0;

    assert((index > REG_R0) && (index <= REG_SP));
    return (unsigned)index;
}

// true if this 'imm' can be encoded as a input operand to a ccmp instruction
/*static*/ bool emitter::emitIns_valid_imm_for_ccmp(INT64 imm)
{
    _ASSERTE(!"NYI");
}

// true if 'imm' can be encoded as an offset in a ldp/stp instruction
/*static*/ bool emitter::canEncodeLoadOrStorePairOffset(INT64 imm, emitAttr attr)
{
    _ASSERTE(!"NYI");
}


/*****************************************************************************
 *
 *  Check if an immediate can use the left shifted by 12 bits encoding
 */

/*static*/ bool emitter::canEncodeWithShiftImmBy12(INT64 imm)
{
    _ASSERTE(!"NYI");
}



/*static*/ bool emitter::canEncodeBitMaskImm(INT64 imm, emitAttr size, emitter::bitMaskImm* wbBMI)
{
}

/************************************************************************
 *
 *  returns true if the 'immDbl' can be encoded using the 'float 8-bit immediate' form.
 *  also returns the encoding if wbFPI is non-null
 *
 */

/*static*/ bool emitter::canEncodeFloatImm8(double immDbl, emitter::floatImm8* wbFPI)
{
    bool   canEncode = false;
    double val       = immDbl;

    int sign = 0;
    if (val < 0.0)
    {
        val  = -val;
        sign = 1;
    }

    int exp = 0;
    while ((val < 1.0) && (exp >= -4))
    {
        val *= 2.0;
        exp--;
    }
    while ((val >= 2.0) && (exp <= 5))
    {
        val *= 0.5;
        exp++;
    }
    exp += 3;
    val *= 16.0;
    int ival = (int)val;

    if ((exp >= 0) && (exp <= 7))
    {
        if (val == (double)ival)
        {
            canEncode = true;

            if (wbFPI != nullptr)
            {
                ival -= 16;
                assert((ival >= 0) && (ival <= 15));

                wbFPI->immSign = sign;
                wbFPI->immExp  = exp ^ 0x4;
                wbFPI->immMant = ival;
                unsigned imm8  = wbFPI->immFPIVal;
                assert((imm8 >= 0) && (imm8 <= 0xff));
            }
        }
    }

    return canEncode;
}

/*static*/ insOpts emitter::optMakeArrangement(emitAttr datasize, emitAttr elemsize)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  For the given 'datasize' and arrangement 'opts'
 *  returns true is the pair specifies a valid arrangement
 */
/*static*/ bool emitter::isValidArrangement(emitAttr datasize, insOpts opt)
{
    _ASSERTE(!"NYI");
}


//  For the given 'arrangement' returns the 'datasize' specified by the vector register arrangement
//  asserts and returns EA_UNKNOWN if an invalid 'arrangement' value is passed
//
/*static*/ emitAttr emitter::optGetDatasize(insOpts arrangement)
{
    _ASSERTE(!"NYI");
}

//  For the given 'arrangement' returns the 'elemsize' specified by the vector register arrangement
//  asserts and returns EA_UNKNOWN if an invalid 'arrangement' value is passed
//
/*static*/ emitAttr emitter::optGetElemsize(insOpts arrangement)
{
    _ASSERTE(!"NYI");
}
/*static*/ insOpts emitter::optWidenElemsizeArrangement(insOpts arrangement)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitAttr emitter::widenDatasize(emitAttr datasize)
{
    _ASSERTE(!"NYI");
}
//  For the given 'srcArrangement' returns the "widen" 'dstArrangement' specifying the destination vector register
//  arrangement
//  asserts and returns INS_OPTS_NONE if an invalid 'srcArrangement' value is passed
//
/*static*/ insOpts emitter::optWidenDstArrangement(insOpts srcArrangement)
{
    _ASSERTE(!"NYI");
}
//  For the given 'conversion' returns the 'dstsize' specified by the conversion option
/*static*/ emitAttr emitter::optGetDstsize(insOpts conversion)
{
    _ASSERTE(!"NYI");
}
//  For the given 'conversion' returns the 'srcsize' specified by the conversion option
/*static*/ emitAttr emitter::optGetSrcsize(insOpts conversion)
{
    _ASSERTE(!"NYI");
}
//    For the given 'size' and 'index' returns true if it specifies a valid index for a vector register of 'size'
/*static*/ bool emitter::isValidVectorIndex(emitAttr datasize, emitAttr elemsize, ssize_t index)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add an instruction with no operands.
 */

void emitter::emitIns(instruction ins)
{
    instrDesc* id  = emitNewInstrSmall(EA_8BYTE);


    id->idIns(ins);
    dispIns(id);
    appendToCurIG(id);
}

/*****************************************************************************
 *
 *  Add an instruction with a single immediate value.
 */

void emitter::emitIns_I(instruction ins, emitAttr attr, ssize_t imm)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add an instruction referencing a single register.
 */

void emitter::emitIns_R(instruction ins, emitAttr attr, regNumber reg, insOpts opt /* = INS_OPTS_NONE */)
{
    insFormat fmt = IF_NONE;

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_br:
        case INS_ret:
            assert(isGeneralRegister(reg));
            fmt = IF_RR;
            break;

        default:
           _ASSERTE(!"NYI");
           break;
    }

    assert(fmt != IF_NONE);

    instrDesc* id = emitNewInstrSmall(attr);

    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idReg1(reg);

    dispIns(id);
    appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing a register and a constant.
 */

void emitter::emitIns_R_I(instruction ins,
                          emitAttr    attr,
                          regNumber   reg,
                          ssize_t     imm,
                          insOpts     opt,     /* = INS_OPTS_NONE */
                          insScalableOpts sopt /* = INS_SCALABLE_OPTS_NONE */
                              DEBUGARG(size_t targetHandle /* = 0 */) DEBUGARG(GenTreeFlags gtFlags /* = GTF_EMPTY */))
{
    emitAttr  size      = EA_SIZE(attr);
    emitAttr  elemsize  = EA_UNKNOWN;
    insFormat fmt       = IF_NONE;
    bool      canEncode = false;
    instrDesc* id = emitNewInstrSC(attr, imm);

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_lgfi:
        case INS_iihf:
        case INS_iilf:
        case INS_nill:
        case INS_chi:
        case INS_cfi:
        case INS_cgfi:
        case INS_clfi:
        case INS_clgfi:
            assert(isValidGeneralDatasize(size));
            assert(insOptsNone(opt)); // No explicit LSL here
            // We will automatically determine the shift based upon the imm
            fmt = IF_RIL_A;
            break;
        case INS_lghi:
        case INS_aghi:
        {
            // Validate immediate fits in 16-bit signed range
            assert(imm >= -32768 && imm <= 32767);
            fmt = IF_RI_A;

            code_t code = emitInsCode(ins, fmt);
            code |= (code_t)reg << 20;
            code |= ((code_t)imm & 0xFFFF);

            //id->idAddr()->iiaSetInstrEncode(code);
            id->idCodeSize();
            break;
        }
        default:
            break;
    } // end switch (ins)

    //assert(canEncode);
    //ssert(fmt != IF_NONE);


    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idInsOpt(opt);

    id->idReg1(reg);

#ifdef DEBUG
    id->idDebugOnlyInfo()->idMemCookie = targetHandle;
    id->idDebugOnlyInfo()->idFlags     = gtFlags;
#endif

    dispIns(id);
    appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing a register and a floating point constant.
 */


//------------------------------------------------------------------------
// emitIns_Mov: Emits a move instruction
//
// Arguments:
//    ins       -- The instruction being emitted
//    attr      -- The emit attribute
//    dstReg    -- The destination register
//    srcReg    -- The source register
//    canSkip   -- true if the move can be elided when dstReg == srcReg, otherwise false
//    insOpts   -- The instruction options
//
void emitter::emitIns_Mov(
    instruction ins, emitAttr attr, regNumber dstReg, regNumber srcReg, bool canSkip, insOpts opt /* = INS_OPTS_NONE */)
{
    assert(IsMovInstruction(ins));
    assert(insOptsNone(opt));

    emitAttr  size     = EA_SIZE(attr);

    if (IsRedundantMov(ins, size, dstReg, srcReg, canSkip))
    {
        // These instructions have no side effect and can be skipped
        return;
    }
    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_lgr:
             assert(isGeneralRegister(dstReg));
             assert(isGeneralRegister(srcReg));
             break;

        case INS_ldgr:
            assert(isVectorRegister(dstReg));
            assert(isGeneralRegister(srcReg));
            assert(EA_SIZE(attr) == EA_8BYTE);
            break;

        case INS_lgdr:
            assert(isGeneralRegister(dstReg));
            assert(isVectorRegister(srcReg));
            assert(EA_SIZE(attr) == EA_8BYTE);
            break;

        case INS_ler:
        case INS_ldr:
            assert(isVectorRegister(dstReg));
            assert(isVectorRegister(srcReg));
            break;

        default:
        {
            unreached();
        }
    }

    emitIns_R_R(ins, attr, dstReg, srcReg, opt);
}

/*****************************************************************************
 *
 *  Add an instruction referencing two registers
 */

void emitter::emitIns_R_R(instruction     ins,
                          emitAttr        attr,
                          regNumber       reg1,
                          regNumber       reg2,
                          insOpts         opt /* = INS_OPTS_NONE */,
                          insScalableOpts sopt /* = INS_SCALABLE_OPTS_NONE */)
{
//    if (IsMovInstruction(ins))
//    {
//        assert(!"Please use emitIns_Mov() to correctly handle move elision");
//        emitIns_Mov(ins, attr, reg1, reg2, /* canSkip */ false, opt);
//    }

    emitAttr  size     = EA_SIZE(attr);
    emitAttr  elemsize = EA_UNKNOWN;
    insFormat fmt      = IF_NONE;

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_cr:
        case INS_cgr:
        case INS_cgfr:
        case INS_clr:
        case INS_clgr:
        case INS_clgfr:
        case INS_ltgr:
        case INS_cebr:
        case INS_cdbr:
        case INS_lgfr:
        case INS_llgfr:
        case INS_lpebr:
        case INS_lpdbr:
        case INS_sqebr:
        case INS_sqdbr:
        case INS_llgcr:
        case INS_llghr:
        case INS_lgbr:
        case INS_lghr:
        case INS_lgr:
        case INS_lr:
        case INS_ler:
        case INS_ldr:
        case INS_vlr:
        case INS_agr:
        case INS_ar:
        case INS_sr:
        case INS_sgr:
        case INS_nr:
        case INS_ngr:
        case INS_xr:
        case INS_xgr:
        case INS_or:
        case INS_ogr:
        case INS_msr:
        case INS_msgr:
            // Distinguish 2-byte RR from 4-byte RRE by encoding width.
            switch (ins)
            {
                case INS_lr:
                case INS_ar:
                case INS_sr:
                case INS_nr:
                case INS_xr:
                case INS_or:
                case INS_cr:
                case INS_clr:
                    fmt = IF_RR;
                    break;
                default:
                    fmt = IF_RRE;
                    break;
            }
            break;

        case INS_dr:
            assert((reg1 & 1) == 0 && "R1 must be even");
            fmt = IF_RR;
            break;

        case INS_dsgr:
        case INS_dlr:
        case INS_dlgr:
            assert((reg1 & 1) == 0 && "R1 must be even");
            fmt = IF_RRE;
            break;
    } // end switch (ins)

    if (needsVectorEncoding(reg1, reg2))
    {
        switch (ins)
        {
            case INS_aebr:  ins = INS_wfasb;  break;
            case INS_adbr:  ins = INS_wfadb;  break;
            case INS_sebr:  ins = INS_wfssb;  break;
            case INS_sdbr:  ins = INS_wfsdb;  break;
            case INS_meebr: ins = INS_wfmsb;  break;
            case INS_mdbr:  ins = INS_wfmdb;  break;
            case INS_debr:  ins = INS_wfdsb;  break;
            case INS_ddbr:  ins = INS_wfddb;  break;
            case INS_cebr:  ins = INS_wfcsb;  break;
            case INS_cdbr:  ins = INS_wfcdb;  break;
            case INS_lcebr: ins = INS_wflcsb; break;
            case INS_lcdbr: ins = INS_wflcdb; break;
            case INS_lpebr: ins = INS_wflpsb; break;
            case INS_lpdbr: ins = INS_wflpdb; break;
            case INS_ldgr:  ins = INS_vlvgg;  break;
            case INS_sqebr: ins = INS_wfsqsb; break;
            case INS_sqdbr: ins = INS_wfsqdb; break;
            case INS_lgdr:  ins = INS_vlgvg;  break;
            case INS_ler:   ins = INS_vlr;    break;
            case INS_ldr:   ins = INS_vlr;    break;
            default: break;
        }
    }

    instrDesc* id = emitNewInstrSmall(attr);

    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idInsOpt(opt);

    id->idReg1(reg1);
    id->idReg2(reg2);

    dispIns(id);
    appendToCurIG(id);
}

/*****************************************************************************
 *
 *  Add an instruction referencing a register and two constants.
 */

void emitter::emitIns_R_I_I(instruction ins,
                            emitAttr    attr,
                            regNumber   reg,
                            ssize_t     imm1,
                            ssize_t     imm2,
                            insOpts opt /* = INS_OPTS_NONE */
                                DEBUGARG(size_t targetHandle /* = 0 */) DEBUGARG(GenTreeFlags gtFlags /* = 0 */))
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add an instruction referencing two registers and a constant.
 */

void emitter::emitIns_R_R_I(instruction     ins,
                            emitAttr        attr,
                            regNumber       reg1,
                            regNumber       reg2,
                            ssize_t         imm,
                            insOpts         opt /* = INS_OPTS_NONE */,
                            insScalableOpts sopt /* = INS_SCALABLE_OPTS_NONE */)
{
    emitAttr  size       = EA_SIZE(attr);
    emitAttr  elemsize   = EA_UNKNOWN;
    insFormat fmt        = IF_NONE;
    bool      isLdSt     = false;
    bool      isLdrStr   = false;
    bool      isSIMD     = false;
    bool      isAddSub   = false;
    bool      setFlags   = false;
    unsigned  scale      = 0;
    bool      unscaledOp = false;


    /* Assign s390x encoding-family format labels for instructions whose
       format-selection switch is inside the #if 0 block above. */
    if (fmt == IF_NONE)
    {
        switch (ins)
        {
            // RXY-a (6 bytes): R1, D2(X2,B2) with 20-bit signed displacement
            case INS_lg:
            case INS_stg:
            case INS_lay:
            case INS_sty:
            case INS_stcy:
            case INS_ley:
            case INS_ldy:
            case INS_stey:
            case INS_stdy:
            case INS_llgf:
            case INS_llgc:
            case INS_llgh:
            case INS_lgb:
            case INS_lgh:
            case INS_lgf:
                fmt = IF_RXY_A;
                break;

            // RX-a (4 bytes): R1, D2(X2,B2) with 12-bit unsigned displacement
            case INS_l:
            case INS_ldr:
            case INS_st:
            case INS_stc:
            case INS_sth:
            case INS_std:
            case INS_ste:
                fmt = IF_RX_A;
                break;

            // RSY-a (6 bytes): R1, R3, D2(B2) — shifts and rotates
            case INS_srak:
            case INS_srag:
            case INS_sllk:
            case INS_sllg:
            case INS_srlk:
            case INS_srlg:
            case INS_rll:
            case INS_rllg:
                fmt = IF_RSY_A;
                break;

            // RIL-a (6 bytes): R1, I2(32-bit signed)
            case INS_afi:
            case INS_agfi:
            case INS_msfi:
            case INS_msgfi:
            case INS_nihf:
            case INS_xihf:
            case INS_oill:
                fmt = IF_RIL_A;
                break;

            default:
                break;
        }
    }

    if (isHighVectorRegister(reg1))
    {
        switch (ins)
        {
            case INS_ley:  ins = INS_vlef;  break;
            case INS_ldy:  ins = INS_vleg;  break;
            case INS_stey: ins = INS_vstef; break;
            case INS_stdy: ins = INS_vsteg; break;
            default: break;
        }
    }

    // v16-v31: fiebra/fidbra become wfisb/wfidb. imm is still the rounding mode.
    if (needsVectorEncoding(reg1, reg2))
    {
        switch (ins)
        {
            case INS_fiebra: ins = INS_wfisb; break;
            case INS_fidbra: ins = INS_wfidb; break;
            default: break;
        }
    }

    instrDesc* id = emitNewInstrSC(attr, imm);

    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idInsOpt(opt);

    id->idReg1(reg1);
    id->idReg2(reg2);

//    if (EA_IS_CNS_TLSGD_RELOC(attr))
//    {
//        assert(imm != 0);
//        id->idSetTlsGD();
//    }
    dispIns(id);
    appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing two registers and a constant.
 *  Also checks for a large immediate that needs a second instruction
 *  and will load it in reg1
 *
 *  - Supports instructions: add, adds, sub, subs, and, ands, eor and orr
 *  - Requires that reg1 is a general register and not SP or ZR
 *  - Requires that reg1 != reg2
 */
void emitter::emitIns_R_R_Imm(instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, ssize_t imm)
{
    _ASSERTE(!"NYI");
}


 /*****************************************************************************
  *
  *  Add an SS-format instruction (Storage-to-Storage, 6 bytes).
  *  SS-format: opc(8) | L(8) | B1(4) | D1(12) | B2(4) | D2(12)
  *  Used for instructions like XC that operate on two memory operands.
  *
  *  Arguments:
  *    ins     - instruction (e.g. INS_xc)
  *    len     - number of bytes (1..256); encoded as L = len-1 in the instruction
  *    baseReg - base register for both source and destination (same for XC)
  *    disp    - 12-bit unsigned displacement (0..4095)
  */

 void emitter::emitIns_SS(instruction ins, int len, regNumber baseReg1, int disp1, regNumber baseReg2, int disp2)
 {
     assert(len >= 1 && len <= 256);
     assert(disp1 >= 0 && disp1 <= 4095);
     assert(disp2 >= 0 && disp2 <= 4095);
     assert(isGeneralRegister(baseReg1));
     assert(isGeneralRegister(baseReg2));
     assert(ins == INS_xc);

     // Pack: high 16 bits = L (len-1), low 16 bits = disp
     ssize_t packed = ((ssize_t)(len - 1) << 24) | (((ssize_t)disp1 & 0xfff) << 12) | ((ssize_t)disp2 & 0xfff);
     instrDesc* id = emitNewInstrCns(EA_PTRSIZE, packed);
     id->idIns(ins);
     id->idInsFmt(IF_NONE);
     id->idReg1(baseReg1);  // B1 = B2 = baseReg (only one register needed)
     id->idReg2(baseReg2);

     dispIns(id);
     appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing three registers.
 */

void emitter::emitIns_R_R_R(instruction     ins,
                            emitAttr        attr,
                            regNumber       reg1,
                            regNumber       reg2,
                            regNumber       reg3,
                            insOpts         opt /* = INS_OPTS_NONE */,
                            insScalableOpts sopt /* = INS_SCALABLE_OPTS_NONE */)
{
    emitAttr  size     = EA_SIZE(attr);
    emitAttr  elemsize = EA_UNKNOWN;
    insFormat fmt      = IF_NONE;

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_mul:
        case INS_msgrkc:
        case INS_ark:
        case INS_agrk:
        case INS_srk:
        case INS_sgrk:
            emitIns_R_R_R_I(ins, attr, reg1, reg2, reg3, 0, opt);
            return;

        case INS_wfasb:
        case INS_wfadb:
        case INS_wfssb:
        case INS_wfsdb:
        case INS_wfmsb:
        case INS_wfmdb:
        case INS_wfdsb:
        case INS_wfddb:
            assert(isVectorRegister(reg1));
            assert(isVectorRegister(reg2));
            assert(isVectorRegister(reg3));
            fmt = IF_DV_3A;
            break;

        case INS_nrk:
        case INS_ngrk:
        case INS_ork:
        case INS_ogrk:
        case INS_xrk:
        case INS_xgrk:
        case INS_ncrk:
        case INS_nork:
        case INS_nogrk:
        case INS_rll:
        case INS_rllg:
        case INS_sllk:
        case INS_srak:
        case INS_srlk:
        case INS_srlg:

            emitIns_R_R_R_I(ins, attr, reg1, reg2, reg3, 0, INS_OPTS_NONE);
            return;
    } // end switch (ins)

    assert(fmt != IF_NONE);

    instrDesc* id = emitNewInstr(attr);

    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idInsOpt(opt);

    id->idReg1(reg1);
    id->idReg2(reg2);
    id->idReg3(reg3);

    dispIns(id);
    appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing three registers and a constant.
 */

void emitter::emitIns_R_R_R_I(instruction     ins,
                              emitAttr        attr,
                              regNumber       reg1,
                              regNumber       reg2,
                              regNumber       reg3,
                              ssize_t         imm,
                              insOpts         opt /* = INS_OPTS_NONE */,
                              emitAttr        attrReg2 /* = EA_UNKNOWN */,
                              insScalableOpts sopt /* = INS_SCALABLE_OPTS_NONE */)
{
    emitAttr  size     = EA_SIZE(attr);
    emitAttr  elemsize = EA_UNKNOWN;
    insFormat fmt      = IF_NONE;
    bool      isLdSt   = false;
    bool      isSIMD   = false;
    bool      isAddSub = false;
    bool      setFlags = false;
    unsigned  scale    = 0;

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_mul:
        case INS_msgrkc:
        case INS_ark:
        case INS_srk:
            setFlags = false;
            isAddSub = true;
            break;

        case INS_stmg:
        case INS_lmg:
            fmt = IF_RSY_A;
            break;

    } // end switch (ins)

    assert(insScalableOptsNone(sopt));
    if (isAddSub)
    {
        bool reg2IsSP = (reg2 == REG_SP);
        assert(!isLdSt);
        assert(isValidGeneralDatasize(size));
        assert(isGeneralRegister(reg3));

    //    if (setFlags || insOptsAluShift(opt)) // Can't encode SP in reg1 with setFlags or AluShift option
    //    {
    //        assert(isGeneralRegisterOrZR(reg1));
    //    }
    //    else
    //    {
    //        assert(isGeneralRegisterOrSP(reg1));
    //        reg1 = encodingSPtoZR(reg1);
    //    }

    //    if (insOptsAluShift(opt)) // Can't encode SP in reg2 with AluShift option
    //    {
    //        assert(isGeneralRegister(reg2));
    //    }
    //    else
    //    {
    //        assert(isGeneralRegisterOrSP(reg2));
    //        reg2 = encodingSPtoZR(reg2);
    //    }

        if (insOptsAnyExtend(opt))
        {
            assert((imm >= 0) && (imm <= 4));
            fmt = IF_RRF_A;
        }
        else if (insOptsAluShift(opt))
        {
            // imm should be non-zero and in [1..63]
            assert(isValidImmShift(imm, size) && (imm != 0));
            fmt = IF_RRF_A;
        }
        else if (imm == 0)
        {
            assert(insOptsNone(opt));

            if (reg2IsSP)
            {
                // To encode the SP register as reg2 we must use the IF_DR_3C encoding
                // and also specify a LSL of zero (imm == 0)
                opt = INS_OPTS_LSL;
                fmt = IF_RRF_A;
            }
            else
            {
                fmt = IF_RRF_A;
            }
        }
        else
        {
            assert(!"Instruction cannot be encoded: Add/Sub IF_DR_3A");
        }
    }

    // Indexed load/store: reg2 is the base, reg3 is the index.
    if (fmt == IF_NONE)
    {
        switch (ins)
        {
            case INS_lg:
            case INS_stg:
            case INS_lay:
            case INS_sty:
            case INS_stcy:
            case INS_ley:
            case INS_ldy:
            case INS_stey:
            case INS_stdy:
            case INS_llgf:
            case INS_llgc:
            case INS_llgh:
            case INS_lgb:
            case INS_lgh:
            case INS_lgf:
                fmt = IF_RXY_A;
                break;
            case INS_l:
            case INS_st:
            case INS_stc:
            case INS_sth:
                fmt = IF_RX_A;
                break;
            default:
                break;
        }
    }

    instrDesc* id = emitNewInstrCns(attr, imm);

    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idInsOpt(opt);

    id->idReg1(reg1);
    id->idReg2(reg2);
    id->idReg3(reg3);

    // Record the attribute for the second register in the pair
    id->idGCrefReg2(GCT_NONE);
    if (attrReg2 != EA_UNKNOWN)
    {
        // Record the attribute for the second register in the pair
        assert((fmt == IF_LS_3B) || (fmt == IF_LS_3C));
        if (EA_IS_GCREF(attrReg2))
        {
            id->idGCrefReg2(GCT_GCREF);
        }
        else if (EA_IS_BYREF(attrReg2))
        {
            id->idGCrefReg2(GCT_BYREF);
        }
    }

    dispIns(id);
    appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing two registers and two constants.
 */

void emitter::emitIns_R_R_I_I(
    instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, int imm1, int imm2, insOpts opt)
{
    _ASSERTE(!"NYI");
}


/*****************************************************************************
 *
 *  Add an instruction referencing a register and a condition code
 */

void emitter::emitIns_R_COND(instruction ins, emitAttr attr, regNumber reg, insCond cond)
{
    _ASSERTE(!"NYI");
}

void emitter::emitIns_BARR(instruction ins, insBarrier barrier)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add an instruction with a static data member operand. If 'size' is 0, the
 *  instruction operates on the address of the static member instead of its
 *  value (e.g. "push offset clsvar", rather than "push dword ptr [clsvar]").
 */

void emitter::emitIns_C(instruction ins, emitAttr attr, CORINFO_FIELD_HANDLE fldHnd, int offs)
{
    NYI("emitIns_C");
}

/*****************************************************************************
 *
 *  Add an instruction referencing stack-based local variable.
 */

void emitter::emitIns_S(instruction ins, emitAttr attr, int varx, int offs)
{
    NYI("emitIns_S");
}

/*****************************************************************************
 *
 *  Add an instruction referencing a register and a stack-based local variable.
 */
void emitter::emitIns_R_S(instruction ins, emitAttr attr, regNumber reg1, int varx, int offs)
{
    emitAttr  size         = EA_SIZE(attr);
    insFormat fmt          = IF_NONE;
    unsigned  scale        = 0;
    bool      isLdrStr     = false;
    bool      isSimple     = true;
    bool      useRegForImm = false;

    assert(offs >= 0);

    /* Figure out the variable's frame position */
    bool    FPbased;
    int     base = emitComp->lvaFrameAddress(varx, &FPbased);
    int     disp = base + offs;
    ssize_t imm  = disp;

    regNumber reg2 = FPbased ? REG_FPBASE : REG_SPBASE;

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_stc:
        case INS_stcy:
        case INS_lgb:
        case INS_llgc:
            scale = 0;
            break;

        case INS_sth:
        case INS_lgh:
        case INS_llgh:
            scale = 1;
            break;

//        case INS_ldrsw:
//            scale = 2;
//            break;

        case INS_st:
        case INS_sty:
        case INS_stg:
        case INS_l:
        case INS_lg:
        case INS_ley:
        case INS_ldy:
            assert(isValidGeneralDatasize(size) || isValidVectorDatasize(size));
            scale    = genLog2(EA_SIZE_IN_BYTES(size));
            isLdrStr = true;
            break;

        case INS_lea:
            ins = INS_lay;
            FALLTHROUGH;

        case INS_lay:
            assert(size == EA_8BYTE);
            isSimple = false;
            scale    = 0;
            break;
        default:
            NYI("emitIns_R_S"); // FP locals?
            return;

    } // end switch (ins)


    if (isHighVectorRegister(reg1))
    {
        switch (ins)
        {
            case INS_ley:  ins = INS_vlef;  break;
            case INS_ldy:  ins = INS_vleg;  break;
            case INS_stey: ins = INS_vstef; break;
            case INS_stdy: ins = INS_vsteg; break;
            default: break;
        }
    }

    instrDesc* id = emitNewInstrCns(attr, imm);

    id->idIns(ins);
    id->idInsFmt(IF_RXY_A);
    id->idInsOpt(INS_OPTS_NONE);

    id->idReg1(reg1);
    id->idReg2(reg2);
    id->idAddr()->iiaLclVar.initLclVarAddr(varx, offs);
    id->idSetIsLclVar();

#ifdef DEBUG
    id->idDebugOnlyInfo()->idVarRefOffs = emitVarRefOffs;
#endif

    dispIns(id);
    appendToCurIG(id);
}

/*****************************************************************************
 *
 *  Add an RSY-format instruction referencing two registers and a displacement / base register.
 *  Encodes RSY-a format shift/rotate instructions (e.g. srlg, sllg, srag, rllg) where:
 *    - reg1: Destination register (R1)
 *    - reg2: Source register (R3)
 *    - varx: Shift count register number (B2), or 0 for REG_R0 (immediate shift)
 *    - offs: 20-bit signed displacement / immediate shift amount (D2)
 */
void emitter::emitIns_R_R_S(
    instruction ins, emitAttr attr, regNumber reg1, regNumber reg2, int varx, int offs)
{
    assert(isGeneralRegister(reg1));
    assert(isGeneralRegister(reg2));

    // For RSY shift/rotate operations (srlg, sllg, srag, rllg), varx is not a stack slot (0 or -1),
    // and offs carries the displacement/shift amount.
    instrDesc* id = emitNewInstrCns(attr, offs);
    id->idIns(ins);
    id->idInsFmt(IF_NONE);
    id->idReg1(reg1);
    id->idReg2(reg2);
    // If varx is used to pass a register number or 0 for REG_R0:
    id->idReg3(varx != 0 ? (regNumber)varx : REG_R0);

    dispIns(id);
    appendToCurIG(id);
}


/*****************************************************************************
 *
 *  Add an instruction referencing a stack-based local variable and a register
 */
void emitter::emitIns_S_R(instruction ins, emitAttr attr, regNumber reg1, int varx, int offs)
{
	//s390xmarker : used in function prolog:- unimplemented
	//return;

    assert(offs >= 0);
    emitAttr  size          = EA_SIZE(attr);
    insFormat fmt           = IF_NONE;
    unsigned  scale         = 0;
    bool      isVectorStore = false;
    bool      isStr         = false;
    bool      isSimple      = true;
    bool      useRegForImm  = false;

    /* Figure out the variable's frame position */
    bool    FPbased;
    int     base = emitComp->lvaFrameAddress(varx, &FPbased);
    int     disp = base + offs;
    ssize_t imm  = disp;

    regNumber reg2 = FPbased ? REG_FPBASE : REG_SPBASE;

    /* Figure out the encoding format of the instruction */
    switch (ins)
    {
        case INS_stc:
            scale = 0;
            assert(isGeneralRegister(reg1));
            break;

        case INS_sth:
            scale = 1;
            assert(isGeneralRegister(reg1));
            break;

        case INS_st:
        case INS_stg:
        case INS_stey:
        case INS_stdy:
            if (isGeneralRegister(reg1))
            {
                assert(isValidGeneralDatasize(size));
                scale = (size == EA_8BYTE) ? 3 : 2;
            }
            isStr = true;
            break;

        default:
            NYI("emitIns_S_R"); // FP locals?
            return;

    } // end switch (ins)


    if (isHighVectorRegister(reg1))
    {
        switch (ins)
        {
            case INS_ley:  ins = INS_vlef;  break;
            case INS_ldy:  ins = INS_vleg;  break;
            case INS_stey: ins = INS_vstef; break;
            case INS_stdy: ins = INS_vsteg; break;
            default: break;
        }
    }

    instrDesc* id = emitNewInstrCns(attr, imm);

    id->idIns(ins);
    id->idInsFmt(IF_RXY_A);
    id->idInsOpt(INS_OPTS_NONE);

    id->idReg1(reg1);
    id->idReg2(reg2);
    id->idAddr()->iiaLclVar.initLclVarAddr(varx, offs);
    id->idSetIsLclVar();

#ifdef DEBUG
    id->idDebugOnlyInfo()->idVarRefOffs = emitVarRefOffs;
#endif

    dispIns(id);
    appendToCurIG(id);
}

/*****************************************************************************
 *
 *  Add an instruction referencing consecutive stack-based local variable slots and two registers
 */
void emitter::emitIns_S_S_R_R(
    instruction ins, emitAttr attr1, emitAttr attr2, regNumber reg1, regNumber reg2, int varx, int offs)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add an instruction referencing stack-based local variable and an immediate
 */
void emitter::emitIns_S_I(instruction ins, emitAttr attr, int varx, int offs, int val)
{
    NYI("emitIns_S_I");
}

/*****************************************************************************
 *
 *  Add an instruction with a register + static member operands.
 *  Constant is stored into JIT data which is adjacent to code.
 *  No relocation is needed. PC-relative offset will be encoded directly into instruction.
 *
 */
void emitter::emitIns_R_C(
    instruction ins, emitAttr attr, regNumber reg, regNumber addrReg, CORINFO_FIELD_HANDLE fldHnd, int offs)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add an instruction with a static member + constant.
 */

void emitter::emitIns_C_I(instruction ins, emitAttr attr, CORINFO_FIELD_HANDLE fldHnd, ssize_t offs, ssize_t val)
{
    NYI("emitIns_C_I");
}

/*****************************************************************************
 *
 *  Add an instruction with a static member + register operands.
 */

void emitter::emitIns_C_R(instruction ins, emitAttr attr, CORINFO_FIELD_HANDLE fldHnd, regNumber reg, int offs)
{
    assert(!"emitIns_C_R not supported for RyuJIT backend");
}

void emitter::emitIns_R_AR(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, int offs)
{
    NYI("emitIns_R_AR");
}


void emitter::emitIns_AR_R(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, int offs)
{
    NYI("emitIns_AR_R");
}

void emitter::emitIns_R_ARR(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, regNumber rg2, int disp)
{
    NYI("emitIns_R_ARR");
}

void emitter::emitIns_ARR_R(instruction ins, emitAttr attr, regNumber ireg, regNumber reg, regNumber rg2, int disp)
{
    NYI("emitIns_R_ARR");
}

void emitter::emitIns_R_ARX(
    instruction ins, emitAttr attr, regNumber ireg, regNumber reg, regNumber rg2, unsigned mul, int disp)
{
    NYI("emitIns_R_ARR");
}

/*****************************************************************************
 *
 *  Record that a jump instruction uses the short encoding
 *
 */
void emitter::emitSetShortJump(instrDescJmp* id)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Add a label instruction.
 */

void emitter::emitIns_R_L(instruction ins, emitAttr attr, BasicBlock* dst, regNumber reg)
{
    assert(dst->HasFlag(BBF_HAS_LABEL));

    insFormat fmt = IF_NONE;

    switch (ins)
    {
        case INS_larl:
            fmt = IF_LARGEADR;
            break;
        default:
            unreached();
    }

    instrDescJmp* id = emitNewInstrJmp();

    id->idIns(ins);
    id->idInsFmt(fmt);
    id->idjShort             = false;
    id->idAddr()->iiaBBlabel = dst;
    id->idReg1(reg);
    id->idOpSize(EA_PTRSIZE);

#ifdef DEBUG
    // Mark the catch return
    if (emitComp->compCurBB->KindIs(BBJ_EHCATCHRET))
    {
        id->idDebugOnlyInfo()->idCatchRet = true;
    }
#endif // DEBUG

    id->idjKeepLong = emitComp->fgInDifferentRegions(emitComp->compCurBB, dst);

#ifdef DEBUG
    if (emitComp->opts.compLongAddress)
        id->idjKeepLong = 1;
#endif // DEBUG

    /* Record the jump's IG and offset within it */

    id->idjIG   = emitCurIG;
    id->idjOffs = emitCurIGsize;

    /* Append this jump to this IG's jump list */

    id->idjNext      = emitCurIGjmpList;
    emitCurIGjmpList = id;

#if EMITTER_STATS
    emitTotalIGjmps++;
#endif

    dispIns(id);
    appendToCurIG(id);
}

/*****************************************************************************
 *
 *  Add a data label instruction.
 */

void emitter::emitIns_R_D(instruction ins, emitAttr attr, unsigned offs, regNumber reg)
{
    NYI("emitIns_R_D");
}

void emitter::emitIns_J_R(instruction ins, emitAttr attr, BasicBlock* dst, regNumber reg)
{
    _ASSERTE(!"NYI");
}

void emitter::emitIns_J(instruction ins, BasicBlock* dst, int instrCount)
{
    instrDescJmp* id = emitNewInstrJmp();
    id->idIns(ins);
    id->idInsFmt(IF_RIL_C);
    id->idOpSize(EA_PTRSIZE);
    if (ins == INS_brasl)
    {
        id->idReg1(REG_R14);
    }

#ifdef DEBUG
    if (ins == INS_brasl && emitComp->compCurBB->KindIs(BBJ_CALLFINALLY))
    {
        id->idDebugOnlyInfo()->idFinallyCall = true;
    }
#endif

    if (dst != nullptr)
    {
        id->idAddr()->iiaBBlabel = dst;
        id->idjKeepLong = true;
    }
    else
    {
        id->idAddr()->iiaSetInstrCount(instrCount);
        id->idjKeepLong = false;
        id->idSetIsBound();
    }
    id->idjShort = false;
    id->idjIG    = emitCurIG;
    id->idjOffs  = emitCurIGsize;
    if (dst != nullptr)
    {
        id->idjNext      = emitCurIGjmpList;
        emitCurIGjmpList = id;
#if EMITTER_STATS
        emitTotalIGjmps++;
#endif
    }
    dispIns(id);
    appendToCurIG(id);
}

/*****************************************************************************
 *
 *  Add a call instruction (direct or indirect).
 *      argSize<0 means that the caller will pop the arguments
 *
 * The other arguments are interpreted depending on callType as shown:
 * Unless otherwise specified, ireg,xreg,xmul,disp should have default values.
 *
 * EC_FUNC_TOKEN       : addr is the method address
 * EC_FUNC_ADDR        : addr is the absolute address of the function
 *
 * If callType is one of these emitCallTypes, addr has to be NULL.
 * EC_INDIR_R          : "call ireg".
 *
 *
 * noSafePoint - force not making this call a safe point in partially interruptible code
 *
 *  Please consult the "debugger team notification" comment in genFnProlog().
 */
/*****************************************************************************
 * Emit a call instruction
 * For s390x, we use BRASL (Branch Relative And Save Long) for direct calls
 * and BASR (Branch And Save Register) for indirect calls
 */

void emitter::emitIns_Call(EmitCallType          callType,
                           CORINFO_METHOD_HANDLE methHnd,
                           INDEBUG_LDISASM_COMMA(CORINFO_SIG_INFO* sigInfo)
                           void*                 addr,
                           ssize_t               argSize,
                           emitAttr              retSize
                               MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(emitAttr secondRetSize),
                           VARSET_VALARG_TP      ptrVars,
                           regMaskTP             gcrefRegs,
                           regMaskTP             byrefRegs,
                           const DebugInfo&      di,
                           regNumber             ireg,
                           regNumber             xreg,
                           unsigned              xmul,
                           ssize_t               disp,
                           bool                  isJump,
			   bool                  noSafePoint)
{
    assert(!isJump); // Tail calls handled separately

    // Create instruction descriptor for call
    instrDesc* id = emitNewInstrCallDir(argSize, ptrVars, gcrefRegs,
                                        byrefRegs, retSize
                                            MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(secondRetSize));

    // Set instruction based on call type
    instruction ins;

    switch (callType)
    {
        case EC_FUNC_TOKEN:
            ins = INS_brasl;
            id->idIns(ins);
            id->idInsOpt(INS_OPTS_NONE);
            id->idReg1(REG_R14);

            // Set target address
            id->idAddr()->iiaAddr = (BYTE*)addr;
            id->idSetIsDspReloc();
            id->idInsFmt(IF_RIL_B_CALL);
            break;

        case EC_INDIR_R:
            ins = INS_basr;
            id->idIns(ins);
            id->idReg1(REG_R14);  // Link register
            id->idReg2(ireg);      // Target address in register
            id->idInsFmt(IF_RR);
            break;
#if 0
        case CT_HELPER:
            ins = INS_brasl;
            id->idIns(ins);
            id->idAddr()->iiaAddr = (BYTE*)addr;
            id->idSetIsDspReloc();
            break;
#endif

        default:
            unreached();
    }

    // Set method handle for GC info
    id->idDebugOnlyInfo();

    //if (methHnd != nullptr)
    //{
    //    id->idCallMethHnd(methHnd);
    //}

    // Append instruction
    appendToCurIG(id);
}


/*static*/ bool emitter::isValidImmCond(ssize_t imm)
{
    _ASSERTE(!"NYI");
}
/*static*/ bool emitter::isValidImmCondFlags(ssize_t imm)
{
    _ASSERTE(!"NYI");
}
/*static*/ bool emitter::isValidImmCondFlagsImm5(ssize_t imm)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeCond(insCond cond)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeInvertedCond(insCond cond)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeFlags(insCflags flags)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeShiftCount(ssize_t imm, emitAttr size)
{
    _ASSERTE(!"NYI");
}

/*static*/ emitter::code_t emitter::insEncodeDatasize(emitAttr size)
{
	//s390xmarker : do we really need this? this toggles a bit in the
	// instruction to treat it as a 64 bit operation instruction
    if (size == EA_8BYTE)
    {
        return 0x80000000; // set the bit at location 31
    }
    else
    {
        assert(size == EA_4BYTE);
        return 0;
    }
}

/*static*/ emitter::code_t emitter::insEncodeDatasizeLS(emitter::code_t code, emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeDatasizeVLS(emitter::code_t code, emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeDatasizeVPLS(emitter::code_t code, emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeDatasizeBF(emitter::code_t code, emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeVectorsize(emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeVectorIndex(emitAttr elemsize, ssize_t index)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeVectorIndex2(emitAttr elemsize, ssize_t index2)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeVectorIndexLMH(emitAttr elemsize, ssize_t index)
{
    _ASSERTE(!"NYI");
}
/*****************************************************************************
 *
 *  Returns the encoding for a shift instruction, ready for insertion into an instruction.
 */
/*static*/ emitter::code_t emitter::insEncodeShiftImmediate(emitAttr size, bool isRightShift, ssize_t shiftAmount)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeElemsize(emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeFloatElemsize(emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeVLSElemsize(emitAttr size)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeShiftType(insOpts opt)
{
    _ASSERTE(!"NYI");
}
/*static*/ emitter::code_t emitter::insEncodeShiftImm12(insOpts opt)
{
    _ASSERTE(!"NYI");
}
BYTE* emitter::emitOutputLoadLabel(BYTE* dst, BYTE* srcAddr, BYTE* dstAddr, instrDescJmp* id)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Output a local jump or other instruction with a pc-relative immediate.
 *  Note that this may be invoked to overwrite an existing jump instruction at 'dst'
 *  to handle forward branch patching.
 */

BYTE* emitter::emitOutputLJ(insGroup* ig, BYTE* dst, instrDesc* i)
{
    instrDescJmp* id = (instrDescJmp*)i;
    unsigned srcOffs;
    unsigned dstOffs;
    BYTE*    srcAddr;
    BYTE*    dstAddr;
    ssize_t  distVal;
    instruction ins = id->idIns();

    srcOffs = emitCurCodeOffs(dst);
    srcAddr = emitOffsetToPtr(srcOffs);

//    dstOffs = id->idAddr()->iiaIGlabel->igOffs;
//    dstAddr = emitOffsetToPtr(dstOffs);
    if (id->idAddr()->iiaHasInstrCount())
    {
        assert(ig != NULL);
        int      instrCount = id->idAddr()->iiaGetInstrCount();
        unsigned insNum     = emitFindInsNum(ig, id);
        if (instrCount < 0)
        {
            assert(insNum + 1 >= (unsigned)(-instrCount));
        }
        dstOffs = ig->igOffs + emitFindOffset(ig, (insNum + 1 + instrCount));
        dstAddr = emitOffsetToPtr(dstOffs);
    }
    else
    {
        dstOffs = id->idAddr()->iiaIGlabel->igOffs;
        dstAddr = emitOffsetToPtr(dstOffs);
    }
    distVal = (ssize_t)(dstAddr - srcAddr);

    if (dstOffs > srcOffs)
    {
        emitFwdJumps = true;
        if (!emitJumpCrossHotColdBoundary(srcOffs, dstOffs))
        {
            dstOffs -= emitOffsAdj;
            distVal -= emitOffsAdj;
        }
        id->idjOffs = dstOffs;
        if (id->idjOffs != dstOffs)
            IMPL_LIMITATION("Method is too large");
    }

    id->idjTemp.idjAddr = (distVal > 0) ? dst : NULL;

    int32_t offset_hw = (int32_t)(distVal / 2);
    code_t op = emitInsCode(ins, IF_NONE);

    if (ins == INS_larl || (ins == INS_brasl))
    {
        S390_RIL_b(dst, op, id->idReg1(), offset_hw);
        return dst;
    }

    unsigned mask;
    switch (ins)
    {
        case INS_j:   mask = 15; break;
        case INS_beq: mask = 8;  break;
        case INS_bne: mask = 7;  break;
        case INS_bgt: mask = 2;  break;
        case INS_ble: mask = 12; break;
        case INS_blt: mask = 4;  break;
        case INS_bge: mask = 10; break;
        case INS_bnl: mask = 3;  break;
        case INS_bl:  mask = 12; break;
        case INS_bo:  mask = 1;  break;
        case INS_bno: mask = 14; break;
        default: unreached();
    }

    S390_RIL_a(dst, op, mask, offset_hw);
    return dst;
}

/*****************************************************************************
 *
 *  Output a short branch instruction.
 */
BYTE* emitter::emitOutputShortBranch(BYTE* dst, instruction ins, insFormat fmt, ssize_t distVal, instrDescJmp* id)
{
    _ASSERTE(!"NYI");

}
/*****************************************************************************
 *
 *  Output a short address instruction.
 */
BYTE* emitter::emitOutputShortAddress(BYTE* dst, instruction ins, insFormat fmt, ssize_t distVal, regNumber reg)
{
    _ASSERTE(!"NYI");
}
/*****************************************************************************
 *
 *  Output a short constant instruction.
 */
BYTE* emitter::emitOutputShortConstant(
    BYTE* dst, instruction ins, insFormat fmt, ssize_t imm, regNumber reg, emitAttr opSize)
{
    _ASSERTE(!"NYI");
}
/*****************************************************************************
 *
 *  Output instructions to load a constant into a vector register.
 */
BYTE* emitter::emitOutputVectorConstant(
    BYTE* dst, ssize_t imm, regNumber dstReg, regNumber addrReg, emitAttr opSize, emitAttr elemSize)
{
    _ASSERTE(!"NYI");
}
unsigned emitter::emitOutputCall(insGroup* ig, BYTE* dst, instrDesc* id, code_t code)
{
    _ASSERTE(!"NYI");
}

unsigned emitter::emitOutput_Instr(BYTE* dst, code_t code)
{
	//s390xmarker: this also needs to be looked into
    assert(sizeof(code_t) == 4);
    BYTE* dstRW    = dst + writeableOffset;
    *((code_t*)dstRW) = code;

    return sizeof(code_t);
}

/*****************************************************************************
 *
 *  Append the machine code corresponding to the given instruction descriptor
 *  to the code block at '*dp'; the base of the code block is 'bp', and 'ig'
 *  is the instruction group that contains the instruction. Updates '*dp' to
 *  point past the generated code, and returns the size of the instruction
 *  descriptor in bytes.
 */

size_t emitter::emitOutputInstr(insGroup* ig, instrDesc* id, BYTE** dp)
{
    BYTE*       dst  = *dp;
    BYTE*       odst = dst;
    code_t      code = 0;
    code_t	op = 0;
    size_t      sz   = emitGetInstrDescSize(id);
    instruction ins  = id->idIns();
    insFormat   fmt  = id->idInsFmt();
    emitAttr    size = id->idOpSize();

#ifdef DEBUG
#if DUMP_GC_TABLES
    bool dspOffs = emitComp->opts.dspGCtbls;
#else
    bool dspOffs = !emitComp->opts.disDiffable;
#endif
#endif // DEBUG

    assert(REG_NA == (int)REG_NA);

    /* What instruction format have we got? */

    switch (ins)
    {
        ssize_t  imm;
        ssize_t  index;
        ssize_t  index2;
        unsigned cmode;
        unsigned immShift;
        emitAttr elemsize;
        emitAttr datasize;
	
        case INS_br:
            assert(ins == INS_br);
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), 0);
            break;

        case INS_ret:
            assert(ins == INS_ret);
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, 0xf, id->idReg1());
            break;

        case INS_st:
            imm = emitGetInsSC(id); //get instruction's constant value
            assert((imm >= 0) && (imm <= 4095)); 
            op = emitInsCode(ins, fmt);
            S390_RX_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_std:
        case INS_ste:
            // rx store of an fp reg. std f0,128(r15) is 6000 f080.
            imm = emitGetInsSC(id);
            assert((imm >= 0) && (imm <= 4095));
            op = emitInsCode(ins, fmt);
            S390_RX_a(dst, op, (id->idReg1() - REG_V0), 0, id->idReg2(), imm);
            break;

        case INS_sty:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert((imm >= -524288) && (imm <= 524287));
            S390_RXY_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_stg:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert((imm >= -524288) && (imm <= 524287));
            S390_RXY_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_stcy:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert((imm >= -524288) && (imm <= 524287));
            S390_RXY_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_stc:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            S390_RX_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_sth:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            S390_RX_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_stmg:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), id->idReg3(), imm);
            break;

        case INS_lmg:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), id->idReg3(), imm);
            break;

        case INS_lay:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RXY_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_l:
            imm = emitGetInsSC(id); //get instruction's constant value
            assert(isValidUimm<12>(imm));
            op = emitInsCode(ins, fmt);
            S390_RX_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_lg:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RXY_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_ley:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RXY_a(dst, op, (id->idReg1() - REG_V0), s390xAddrIndex(id), id->idReg2(), imm);
            break;
        
        case INS_ldy:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RXY_a(dst, op, (id->idReg1() - REG_V0), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_lgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_ler:
        case INS_ldr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;

        case INS_vlr:
        {
            op = emitInsCode(INS_vlr, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 0, 0, rxb);
            break;
        }

        case INS_lgfi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_iihf:
            imm = emitGetInsSC(id);
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_iilf:
            imm = emitGetInsSC(id);
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_cfi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_cgfi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_clfi:
            imm = emitGetInsSC(id);
            assert(isValidUimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_clgfi:
            imm = emitGetInsSC(id);
            assert(isValidUimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_chi:
        case INS_aghi:
        case INS_lghi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<16>(imm));
            op = emitInsCode(ins, fmt);
            S390_RI_a(dst, op, id->idReg1(), imm);
            break;

        case INS_nill:
            imm = emitGetInsSC(id);
            assert(isValidUimm<16>(imm));
            op = emitInsCode(ins, fmt);
            S390_RI_a(dst, op, id->idReg1(), imm);
            break;

	    case INS_nop:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, 0, 0);
            break;

        case INS_ark:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_agrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_srk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_sgrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_nrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_ngrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_ork:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_ogrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_xgrk:
        case INS_xrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_ncrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_mul:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
        break;

        case INS_lr:
        case INS_cr:
        case INS_clr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_cgr:
        case INS_cgfr:
        case INS_clgr:
        case INS_clgfr:
        case INS_ltgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_j:
        case INS_beq:
        case INS_bne:
        case INS_bgt:
        case INS_ble:
        case INS_blt:
        case INS_bge:
        case INS_bo:
        case INS_bno:
        case INS_bl:
        case INS_bnl:
        case INS_larl:
            dst = emitOutputLJ(ig, dst, id);
            sz = sizeof(instrDescJmp);
            break;

        case INS_msgrkc:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg3(), id->idReg1(), id->idReg2());
            break;

        case INS_aebr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_adbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;

        case INS_lgdr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), (id->idReg2() - REG_V0));
            break;

        case INS_sebr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_sdbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_meebr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_mdbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_debr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_ddbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_cebr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_cdbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_lcebr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;
        
        case INS_lcdbr:
        case INS_lpebr:
        case INS_lpdbr:
        case INS_sqebr:
        case INS_sqdbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;

        case INS_fiebra:
        case INS_fidbra:
        {
            // rrff-e is m3, m4, r1, r2. fidbra f0,4,f0,4 is b35f4400.
            op  = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert((imm >= 0) && (imm <= 7));
            unsigned r1 = id->idReg1() - REG_V0;
            unsigned r2 = id->idReg2() - REG_V0;
            assert(r1 <= 15);
            assert(r2 <= 15);
            dst += emitOutputLong(dst, (op << 16) | ((unsigned)imm << 12) | (4u << 8) | (r1 << 4) | r2);
            break;
        }

        case INS_ldgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), id->idReg2());
            break;

        case INS_stey:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RXY_a(dst, op, (id->idReg1() - REG_V0), s390xAddrIndex(id), id->idReg2(), imm);
            break;
        
        case INS_stdy:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidSimm<20>(imm));
            S390_RXY_a(dst, op, (id->idReg1() - REG_V0), s390xAddrIndex(id), id->idReg2(), imm);
            break;

        case INS_wfasb:
        case INS_wfssb:
        case INS_wfmsb:
        case INS_wfdsb:
        case INS_wfadb:
        case INS_wfsdb:
        case INS_wfmdb:
        case INS_wfddb:
        {
            op = emitInsCode(ins, fmt);
            regNumber r1 = id->idReg1();
            regNumber r2 = (fmt == IF_DV_3A) ? id->idReg2() : id->idReg1();
            regNumber r3 = (fmt == IF_DV_3A) ? id->idReg3() : id->idReg2();
            unsigned v1 = r1 - REG_V0;
            unsigned v2 = r2 - REG_V0;
            unsigned v3 = r3 - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            assert(v3 <= 31);
            uint8_t rxb = calcRXB(r1, r2, r3);
            unsigned m4 = ((ins == INS_wfasb) || (ins == INS_wfssb) || (ins == INS_wfmsb) || (ins == INS_wfdsb)) ? 2 : 3;
            S390_VRR_c(dst, op, v1, v2, v3, 0, 8, m4, rxb);
            break;
        }
        
        case INS_wfcsb:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 0, 2, rxb);
            break;
        }
        
        case INS_wfcdb:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 0, 3, rxb);
            break;
        }
        
        case INS_wflcsb:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 8, 2, rxb);
            break;
        }
        
        case INS_wflcdb:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 8, 3, rxb);
            break;
        }

        case INS_wflpsb:
        case INS_wflpdb:
        {
            // load positive. m4=2, m5=8, m3=2 (float) or 3 (double).
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            unsigned m3 = (ins == INS_wflpsb) ? 2 : 3;
            S390_VRR_a(dst, op, v1, v2, 2, 8, m3, rxb);
            break;
        }

        case INS_wfisb:
        case INS_wfidb:
        {
            // m4 = rounding mode, m5=8, m3=2/3.
            op  = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert((imm >= 0) && (imm <= 7));
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            unsigned m3 = (ins == INS_wfisb) ? 2 : 3;
            S390_VRR_a(dst, op, v1, v2, (unsigned)imm, 8, m3, rxb);
            break;
        }

        case INS_wfmaxsb:
        case INS_wfmaxdb:
        case INS_wfminsb:
        case INS_wfmindb:
        {
            // m6: 1=Max/Min, 4=MaxNumber/MinNumber. m5=8, m4=2/3.
            op  = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert((imm == 1) || (imm == 4));
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            unsigned v3 = id->idReg3() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            assert(v3 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2(), id->idReg3());
            unsigned m4 = ((ins == INS_wfmaxsb) || (ins == INS_wfminsb)) ? 2 : 3;
            S390_VRR_c(dst, op, v1, v2, v3, (unsigned)imm, 8, m4, rxb);
            break;
        }

        case INS_wfsqsb:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 0, 2, rxb);
            break;
        }
        case INS_wfsqdb:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            unsigned v2 = id->idReg2() - REG_V0;
            assert(v1 <= 31);
            assert(v2 <= 31);
            uint8_t rxb = calcRXB(id->idReg1(), id->idReg2());
            S390_VRR_a(dst, op, v1, v2, 0, 0, 3, rxb);
            break;
        }
        
        case INS_vlvgg:
        {
            op = emitInsCode(ins, fmt);
            unsigned v1 = id->idReg1() - REG_V0;
            assert(v1 <= 31);
            uint8_t rxb = calcRXB(id->idReg1());
            S390_VRS_b(dst, op, v1, id->idReg2(), 0, 0, 3, rxb);
            break;
        }

        case INS_vlgvg:
        {
            op = emitInsCode(ins, fmt);
            uint8_t r1 = id->idReg1();
            unsigned v3 = id->idReg2() - REG_V0;
            assert(v3 <= 31);
            uint8_t rxb = calcRXB(REG_V0, REG_V0, id->idReg2());
            S390_VRS_c(dst, op, r1, v3, 0, 0, 3, rxb);
            break;
        }
        
        case INS_vlef:
        case INS_vstef:
        {
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            unsigned v1 = id->idReg1() - REG_V0;
            assert(v1 <= 31);
            uint8_t rxb = calcRXB(id->idReg1());
            S390_VRX(dst, op, v1, 0, id->idReg2(), imm, 0, rxb);
            break;
        }
        
        case INS_vleg:
        case INS_vsteg:
        {
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            unsigned v1 = id->idReg1() - REG_V0;
            assert(v1 <= 31);
            uint8_t rxb = calcRXB(id->idReg1());
            S390_VRX(dst, op, v1, 0, id->idReg2(), imm, 0, rxb);
            break;
        }
        case INS_cfebr:
            op = emitInsCode(ins, fmt);
            S390_RRF_2(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0);
            break;

        case INS_cfdbr:
            op = emitInsCode(ins, fmt);
            S390_RRF_2(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0);
            break;

        case INS_cgebr:
            op = emitInsCode(ins, fmt);
            S390_RRF_2(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0);
            break;

        case INS_cgdbr:
            op = emitInsCode(ins, fmt);
            S390_RRF_2(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0);
            break;

        case INS_clfebr:
            op = emitInsCode(ins, fmt);
            S390_RRF_4(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0, 0);
            break;

        case INS_clfdbr:
            op = emitInsCode(ins, fmt);
            S390_RRF_4(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0, 0);
            break;

        case INS_clgebr:
            op = emitInsCode(ins, fmt);
            S390_RRF_4(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0, 0);
            break;

        case INS_clgdbr:
            op = emitInsCode(ins, fmt);
            S390_RRF_4(dst, op, id->idReg1(), 5, id->idReg2() - REG_V0, 0);
            break;

        case INS_cefbr:
        case INS_cdfbr:
        case INS_cegbr:
        case INS_cdgbr:
            op = emitInsCode(ins, fmt);
            S390_RRF_2(dst, op, (id->idReg1() - REG_V0), 0, id->idReg2());
            break;

        case INS_celfbr:
        case INS_cdlfbr:
        case INS_celgbr:
        case INS_cdlgbr:
            op = emitInsCode(ins, fmt);
            S390_RRF_4(dst, op, (id->idReg1() - REG_V0), 0, id->idReg2(), 0);
            break;

        case INS_ldebr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;

        case INS_ledbr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, (id->idReg1() - REG_V0), (id->idReg2() - REG_V0));
            break;

        case INS_afi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_agfi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_msfi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_msgfi:
            imm = emitGetInsSC(id);
            assert(isValidSimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_oill:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            assert(isValidUimm<16>(imm));
            S390_RI(dst, op, id->idReg1(), 0x80);
            break;

        case INS_srak:
        case INS_srag:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id) & 0x3f;
            assert(isValidSimm<20>(imm));
            if (!id->idIsSmallDsc())
            {
                S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), id->idReg3(), imm);
            }
            else
            {
                // constant count: B2 = r0, D2 = imm
                S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), REG_R0, imm);
            }
            break;

        case INS_sllk:
        case INS_sllg:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id) & 0x3f;
            assert(isValidSimm<20>(imm));
            if (!id->idIsSmallDsc())
            {
                S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), id->idReg3(), imm);
            }
            else
            {
                S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), REG_R0, imm);
            }
            break;

        case INS_nilf:
	    case INS_nihf:
            imm = emitGetInsSC(id);
            assert(isValidUimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_xihf:
            imm = emitGetInsSC(id);
            assert(isValidUimm<32>(imm));
            op = emitInsCode(ins, fmt);
            S390_RIL_a(dst, op, id->idReg1(), imm);
            break;

        case INS_dr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_dsgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_dlr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_dlgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_srdl:
        case INS_srda:
            imm = emitGetInsSC(id);
            assert(isValidUimm<12>(imm));
            op  = emitInsCode(ins, fmt);
            S390_RS_a(dst, op, id->idReg1(), 0, 0, imm);
            break;

        case INS_llgcr:
        case INS_llghr:
        case INS_lgbr:
        case INS_lghr:
        case INS_llgfr:
        case INS_lgfr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_nork:
        case INS_nogrk:
            op = emitInsCode(ins, fmt);
            S390_RRF_a(dst, op, id->idReg1(), id->idReg2(), id->idReg3());
            break;

        case INS_brasl:
            //imm = id->idAddr()->iiaGetJitDataOffset();
            // TODO-S390X: move the relative offset and relocation handling for calls into emitOutputLJ
            if (!id->idIsCall())
            {
                dst = emitOutputLJ(ig, dst, id);
                sz  = sizeof(instrDescJmp);
                break;
            }
            imm = 0;
            op = emitInsCode(ins, fmt);
            assert((id->idReg1() >= 0) && (id->idReg1() <= 15));
            assert((imm >= -0x80000000LL) && (imm <= 0x7FFFFFFFLL));
            {
                BYTE* braslStart = dst;
                S390_RIL_b(dst, op, id->idReg1(), imm);
               
                if (id->idIsDspReloc())
                {
                    emitRecordRelocation((void*)(braslStart + 2),id->idAddr()->iiaAddr,IMAGE_REL_S390X_PC32DBL);
                }
            }
            break; 
        case INS_basr:
        case INS_lcr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_lcgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_rll:
        case INS_rllg:
        case INS_srlk:
        case INS_srlg:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id) & 0x3f;
            assert(isValidSimm<20>(imm));
            if (!id->idIsSmallDsc())
            {
                S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), id->idReg3(), imm);
            }
            else
            {
                // constant count: B2 = r0, D2 = imm
                S390_RSY_a(dst, op, id->idReg1(), id->idReg2(), REG_R0, imm);
            }
            break;

        case INS_llgf:
        case INS_llgc:
        case INS_llgh:
        case INS_lgb:
        case INS_lgh:
        case INS_lgf:
            op = emitInsCode(ins, fmt);
            imm = emitGetInsSC(id);
            S390_RXY_a(dst, op, id->idReg1(), s390xAddrIndex(id), id->idReg2(), imm);
            break;
        
        case INS_bras:
           op = emitInsCode(ins, fmt);
           S390_RI(dst, op, id->idReg1(), 0);
           break;

        case INS_xgr:
           op = emitInsCode(ins, fmt);
           S390_RRE(dst, op, id->idReg1(), id->idReg2());
           break;

        case INS_xr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_or:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_ogr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_nr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_ngr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_msgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_msr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_ar:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_agr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_sr:
            op = emitInsCode(ins, fmt);
            S390_RR(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_sgr:
            op = emitInsCode(ins, fmt);
            S390_RRE(dst, op, id->idReg1(), id->idReg2());
            break;

        case INS_break:
           op = emitInsCode(ins, fmt); //no-op
           dst += emitOutputWord(dst, op);
           break;

        case INS_xc:
         {
             imm    = emitGetInsSC(id);
             op     = emitInsCode(ins, fmt);
             int L  = (int)((imm >> 24) & 0xff);   // len-1
             int d1 = (int)((imm >> 12) & 0xfff);   // 12-bit displacement 1
             int d2 = (int)(imm & 0xfff);           // 12-bit displacement 2
             int b1 = (int)id->idReg1();            // base register 1
             int b2 = (int)id->idReg2();
             S390_SS_a(dst, op, L, b1, d1, b2, d2);
             break;
         }

        default:
            _ASSERTE(!"NYI");
            break;
    }

// s390xmarker: while implementing arch specfic's for  GC lookout for the below.
#ifdef DEBUG
    /* Make sure we set the instruction descriptor size correctly */

    size_t expected = emitSizeOfInsDsc(id);
    assert(sz == expected);

    if (emitComp->opts.disAsm || emitComp->verbose)
    {
        emitDispIns(id, false, dspOffs, true, emitCurCodeOffs(odst), *dp, (dst - *dp), ig);
    }

    if (emitComp->compDebugBreak)
    {
        // For example, set JitBreakEmitOutputInstr=a6 will break when this method is called for
        // emitting instruction a6, (i.e. IN00a6 in jitdump).
        if ((unsigned)JitConfig.JitBreakEmitOutputInstr() == id->idDebugOnlyInfo()->idNum)
        {
            assert(!"JitBreakEmitOutputInstr reached");
        }
    }

    // Output any delta in GC info.
    if (EMIT_GC_VERBOSE || emitComp->opts.disasmWithGC)
    {
        emitDispGCInfoDelta();
    }
#else
    if (emitComp->opts.disAsm)
    {
        size_t expected = emitSizeOfInsDsc(id);
        assert(sz == expected);
        emitDispIns(id, false, 0, true, emitCurCodeOffs(odst), *dp, (dst - *dp), ig);
    }
#endif

    /* All instructions are expected to generate code */

    assert(*dp != dst || id->idIsEmptyAlign());

    *dp = dst;

    return sz;
}

/*****************************************************************************/
/*****************************************************************************/

/*****************************************************************************
 *
 *  Display a comma
 */
void emitter::emitDispComma()
{
    printf(", ");
}

/*****************************************************************************
 *
 *  Display the instruction name
 */
void emitter::emitDispInst(instruction ins)
{
    const char* insstr = codeGen->genInsName(ins);
    size_t      len    = strlen(insstr);

    /* Display the instruction name */

    printf("%s", insstr);

    //
    // Add at least one space after the instruction name
    // and add spaces until we have reach the normal size of 8
    do
    {
        printf(" ");
        len++;
    } while (len < 8);
}

/*****************************************************************************
 *
 *  Display an immediate value
 */
void emitter::emitDispImm(ssize_t imm, bool addComma, bool alwaysHex /* =false */, bool isAddrOffset /* =false */)
{
    if (isAddrOffset)
    {
        alwaysHex = true;
    }
    else if (imm == 0)
    {
        // Non-offset values of zero are never displayed as hex.
        alwaysHex = false;
    }

    // Munge any pointers if we want diff-able disassembly.
    // Since some may be emitted as partial words, print as diffable anything that has
    // significant bits beyond the lowest 8-bits.
    if (emitComp->opts.disDiffable)
    {
        ssize_t top56bits = (imm >> 8);
        if ((top56bits != 0) && (top56bits != -1))
            imm = 0xD1FFAB1E;
    }

    if (!alwaysHex && (imm > -1000) && (imm < 1000))
    {
        printf("%d", (int)imm);
    }
    else
    {
        if ((imm < 0) && ((imm & 0xFFFFFFFF00000000LL) == 0xFFFFFFFF00000000LL))
        {
            printf("-");
            imm = -imm;
        }

        if ((imm & 0xFFFFFFFF00000000LL) != 0)
        {
            if (isAddrOffset)
            {
                printf("0x%llX", imm);
            }
            else
            {
                printf("0x%llx", imm);
            }
        }
        else
        {
            printf("0x%02X", (unsigned)imm);
        }
    }

    if (addComma)
        emitDispComma();
}

/*****************************************************************************
 *
 *  Display an immediate value as an index operation
 */
void emitter::emitDispElementIndex(const ssize_t imm, const bool addComma)
{
    _ASSERTE(!"NYI");
}
/*****************************************************************************
 *
 *  Display an immediate with an optional left-shift.
 */
void emitter::emitDispImmOptsLSL(ssize_t imm, bool hasShift, unsigned shiftAmount)
{
    _ASSERTE(!"NYI");
}
void emitter::emitDispCond(insCond cond)
{
    _ASSERTE(!"NYI");
}
void emitter::emitDispFlags(insCflags flags)
{
    _ASSERTE(!"NYI");
}
void emitter::emitDispBarrier(insBarrier barrier)
{
    _ASSERTE(!"NYI");
}
void emitter::emitDispShiftOpts(insOpts opt)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Prints the encoding for the Extend Type encoding
 */

void emitter::emitDispExtendOpts(insOpts opt)
{
    _ASSERTE(!"NYI");
}

//------------------------------------------------------------------------
// emitDispReg: Display a general-purpose register name or SIMD and floating-point scalar register name
//
void emitter::emitDispReg(regNumber reg, emitAttr attr, bool addComma)
{
    emitAttr size = EA_SIZE(attr);
    printf(emitRegName(reg, size));

    if (addComma)
        emitDispComma();
}

//------------------------------------------------------------------------
// emitDispVectorReg: Display a SIMD vector register name with an arrangement suffix
//
void emitter::emitDispVectorReg(regNumber reg, insOpts opt, bool addComma)
{
    _ASSERTE(!"NYI");
}
//------------------------------------------------------------------------
// emitDispVectorRegIndex: Display a SIMD vector register name with element index
//
void emitter::emitDispVectorRegIndex(regNumber reg, emitAttr elemsize, ssize_t index, bool addComma)
{
    _ASSERTE(!"NYI");
}
//------------------------------------------------------------------------
// emitDispVectorRegList: Display a SIMD vector register list
//
void emitter::emitDispVectorRegList(regNumber firstReg, unsigned listSize, insOpts opt, bool addComma)
{
    _ASSERTE(!"NYI");
}
//------------------------------------------------------------------------
// emitDispVectorElemList: Display a SIMD vector element list
//
void emitter::emitDispVectorElemList(
    regNumber firstReg, unsigned listSize, emitAttr elemsize, unsigned index, bool addComma)
{
    _ASSERTE(!"NYI");
}
//------------------------------------------------------------------------
// emitDispArrangement: Display a SIMD vector arrangement suffix
//
void emitter::emitDispArrangement(insOpts opt)
{
    _ASSERTE(!"NYI");
}
//------------------------------------------------------------------------
// emitDispElemsize: Display a SIMD vector element suffix
//
void emitter::emitDispElemsize(emitAttr elemsize)
{
    _ASSERTE(!"NYI");
}
//------------------------------------------------------------------------
// emitDispShiftedReg: Display a register with an optional shift operation
//
void emitter::emitDispShiftedReg(regNumber reg, insOpts opt, ssize_t imm, emitAttr attr)
{
    _ASSERTE(!"NYI");
}
/*****************************************************************************
 *
 *  Display a register with an optional extend and scale operations
 */
void emitter::emitDispExtendReg(regNumber reg, insOpts opt, ssize_t imm)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Display (optionally) the instruction encoding in hex
 */

void emitter::emitDispInsHex(instrDesc* id, BYTE* code, size_t sz)
{
    if (!emitComp->opts.disCodeBytes)
    {
        return;
    }

    // We do not display the instruction hex if we want diff-able disassembly
    if (!emitComp->opts.disDiffable)
    {
        if (sz == 2)
        {
            printf("  %04X    ", (*((code_t*)code)));
	}
        else if (sz == 4)
        {
            printf("  %08X    ", (*((code_t*)code)));
	}
        else if (sz == 6)
        {
            printf("  %12X    ", (*((code_t*)code)));
	}
       else
       {
           printf("              ");
       }
    }
}

/*****************************************************************************
 *
 *  Handles printing of LARGEJMP pseudo-instruction.
 */

void emitter::emitDispLargeJmp(
    instrDesc* id, bool isNew, bool doffs, bool asmfm, unsigned offset, BYTE* pCode, size_t sz, insGroup* ig)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Wrapper for emitter::emitDispInsHelp() that handles special large jump
 *  pseudo-instruction.
 */

void emitter::emitDispIns(
    instrDesc* id, bool isNew, bool doffs, bool asmfm, unsigned offset, BYTE* pCode, size_t sz, insGroup* ig)
{
    // Special case: IF_LARGEJMP

    if ((id->idInsFmt() == IF_LARGEJMP) && id->idIsBound())
    {
        // This is a pseudo-instruction format representing a large conditional branch. See the comment
        // in emitter::emitOutputLJ() for the full description.
        //
        // For this pseudo-instruction, we will actually generate:
        //
        //      b<!cond> L_not  // 4 bytes. Note that we reverse the condition.
        //      b L_target      // 4 bytes.
        //   L_not:
        //
        // These instructions don't exist in the actual instruction stream, so we need to fake them
        // up to display them.
        emitDispLargeJmp(id, isNew, doffs, asmfm, offset, pCode, sz, ig);
    }
    else
    {
        emitDispInsHelp(id, isNew, doffs, asmfm, offset, pCode, sz, ig);
    }
}

//--------------------------------------------------------------------
// emitDispInsHelp: Dump the given instruction to jitstdout.
//
// Arguments:
//   id - The instruction
//   isNew - Whether the instruction is newly generated (before encoding).
//   doffs - If true, always display the passed-in offset.
//   asmfm - Whether the instruction should be displayed in assembly format.
//           If false some additional information may be printed for the instruction.
//   offset - The offset of the instruction. Only displayed if doffs is true or if
//            !isNew && !asmfm.
//   code - Pointer to the actual code, used for displaying the address and encoded bytes
//          if turned on.
//   sz - The size of the instruction, used to display the encoded bytes.
//   ig - The instruction group containing the instruction.
//
void emitter::emitDispInsHelp(
    instrDesc* id, bool isNew, bool doffs, bool asmfm, unsigned offset, BYTE* pCode, size_t sz, insGroup* ig)
{
#ifdef DEBUG
    if (EMITVERBOSE)
    {
        unsigned idNum =
            id->idDebugOnlyInfo()->idNum; // Do not remove this!  It is needed for VisualStudio conditional breakpoints

        printf("IN%04x: ", idNum);
    }
#endif

    if (pCode == NULL)
    {
        sz = 0;
    }

    if (!isNew && !asmfm && sz)
    {
        doffs = true;
    }

    /* Display the instruction address */

    emitDispInsAddr(pCode);

    /* Display the instruction offset */

    emitDispInsOffs(offset, doffs);

    BYTE* pCodeRW = nullptr;
    if (pCode != nullptr)
    {
        /* Display the instruction hex code */
        assert(((pCode >= emitCodeBlock) && (pCode < emitCodeBlock + emitTotalHotCodeSize)) ||
              ((pCode >= emitColdCodeBlock) && (pCode < emitColdCodeBlock + emitTotalColdCodeSize)));

        pCodeRW = pCode + writeableOffset;
    }

    emitDispInsHex(id, pCodeRW, sz);

    printf("      ");

    /* Get the instruction and format */

    instruction ins = id->idIns();
    insFormat   fmt = id->idInsFmt();

    emitDispInst(ins);

    /* If this instruction has just been added, check its size */

    assert(isNew == false || (int)emitSizeOfInsDsc(id) == emitCurIGfreeNext - (BYTE*)id);

    /* Figure out the operand size */
    emitAttr size = id->idOpSize();
    emitAttr attr = size;
    if (id->idGCref() == GCT_GCREF)
        attr = EA_GCREF;
    else if (id->idGCref() == GCT_BYREF)
        attr = EA_BYREF;

    switch (fmt)
    {
        ssize_t      imm;
        int          doffs;
        unsigned     scale;
        unsigned     immShift;
        bool         hasShift;
        const char*  methodName;
        emitAttr     elemsize;
        emitAttr     datasize;
        emitAttr     srcsize;
        emitAttr     dstsize;
        ssize_t      index;
        ssize_t      index2;
        unsigned     registerListSize;
        const char*  targetName;


        // ==============================================================
        // s390x encoding-family display cases.
        // ==============================================================

        // --------------------------------------------------------------
        // RR (2 bytes)  R1, R2
        //   e.g.  lr r1, r2 / ar r1, r2 / basr r14, r1 / bcr mask, r2
        // --------------------------------------------------------------
        case IF_RR:
            emitDispReg(id->idReg1(), size, true);
            emitDispReg(id->idReg2(), EA_8BYTE, false);
            break;

        // --------------------------------------------------------------
        // RRE (4 bytes)  R1, R2
        //   e.g.  lgr r1, r2 / agr r1, r2 / sgr r1, r2 / lcgr r1, r2
        //         llgcr r1, r2 (size=EA_1BYTE: source width hint, not a sub-reg)
        //         llghr r1, r2 (size=EA_2BYTE: source width hint, not a sub-reg)
        // --------------------------------------------------------------
        case IF_RRE:
            // GPRs on s390x have no byte/halfword sub-register names
            // display the 64-bit register name regardless of source operand width.
            emitDispReg(id->idReg1(), EA_8BYTE, true);
            emitDispReg(id->idReg2(), EA_8BYTE, false);
            break;

        // --------------------------------------------------------------
        // RRF-a (4 bytes)  R1, R2, R3   (distinct operands)
        //   e.g.  ark r1, r2, r3 / agrk r1, r2, r3 / sgrk r1, r2, r3
        // --------------------------------------------------------------
        case IF_RRF_A:
            emitDispReg(id->idReg1(), size, true);
            emitDispReg(id->idReg2(), size, true);
            emitDispReg(id->idReg3(), size, false);
            break;

        // --------------------------------------------------------------
        // RI-a (4 bytes)  R1, I2(16-bit signed)
        //   e.g.  ahi r1, #imm16 / aghi r15, #-160 / lghi r0, #0
        // --------------------------------------------------------------
        case IF_RI_A:
            emitDispReg(id->idReg1(), size, true);
            emitDispImm(emitGetInsSC(id), false);
            break;

        // --------------------------------------------------------------
        // RIL-a (6 bytes)  R1, I2(32-bit signed)
        //   e.g.  lgfi r1, #imm32 / agfi r1, #imm32 / iilf r1, #imm32
        // --------------------------------------------------------------
        case IF_RIL_A:
            emitDispReg(id->idReg1(), size, true);
            emitDispImm(emitGetInsSC(id), false);
            break;

        // --------------------------------------------------------------
        // RIL-b (6 bytes)  R1, RI2   (PC-relative call)
        //   e.g.  brasl r14, <reloc-or-label>
        // --------------------------------------------------------------
        case IF_RIL_B:
	case IF_RIL_B_CALL:
            emitDispReg(id->idReg1(), EA_8BYTE, true);
            if (id->idIsDspReloc())
            {
                printf("reloc(0x%llx)", (unsigned long long)(size_t)id->idAddr()->iiaAddr);
            }
            else if (id->idIsBound())
            {
                emitPrintLabel(id->idAddr()->iiaIGlabel);
            }
            else
            {
                printf("L_M%03u_" FMT_BB,
                       emitComp->compMethodID,
                       id->idAddr()->iiaBBlabel->bbNum);
            }
            break;

        // --------------------------------------------------------------
        // RI-c  (4 bytes)  M1, RI2   (16-bit PC-rel branch)
        // RIL-c (6 bytes)  M1, RI2   (32-bit PC-rel branch)
        //   e.g.  brc 0xf, label / brcl 0xf, label
        // --------------------------------------------------------------
        case IF_RI_C:
        case IF_RIL_C:
            if (id->idAddr()->iiaHasInstrCount())
            {
                int instrCount = id->idAddr()->iiaGetInstrCount();
                printf("pc%s%d instructions",
                       (instrCount >= 0) ? "+" : "", instrCount);
            }
            else if (id->idIsBound())
            {
                emitPrintLabel(id->idAddr()->iiaIGlabel);
            }
            else
            {
                printf("L_M%03u_" FMT_BB,
                       emitComp->compMethodID,
                       id->idAddr()->iiaBBlabel->bbNum);
            }
            break;

        // --------------------------------------------------------------
        // RX-a (4 bytes)  R1, D2(X2,B2)   (12-bit unsigned displacement)
        //   e.g.  l r1, 0(r2) / st r1, 4(r2) / stc r1, 0(r15)
        // --------------------------------------------------------------
        case IF_RX_A:
            imm = emitGetInsSC(id);
            emitDispReg(id->idReg1(), size, true);
            printf("%d(", (int)imm);
            {
                unsigned x2 = s390xAddrIndex(id);
                if (x2 != 0)
                {
                    emitDispReg((regNumber)x2, EA_8BYTE, true);
                }
            }
            emitDispReg(id->idReg2(), EA_8BYTE, false);
            printf(")");
            break;

        // --------------------------------------------------------------
        // RXY-a (6 bytes)  R1, D2(X2,B2)   (20-bit displacement)
        //   Used for lclVar stack accesses and explicit pointer ld/st.
        //   e.g.  stg r6, -160(r15) / lg r1, 8(r2) / lay r1, 0(r2)
        // --------------------------------------------------------------
        case IF_RXY_A:
            imm = emitGetInsSC(id);
            emitDispReg(id->idReg1(), size, true);
            printf("%d(", (int)imm);
            {
                unsigned x2 = s390xAddrIndex(id);
                if (x2 != 0)
                {
                    emitDispReg((regNumber)x2, EA_8BYTE, true);
                }
            }
            emitDispReg(id->idReg2(), EA_8BYTE, false);
            printf(")");
            break;

        // --------------------------------------------------------------
        // RSY-a (6 bytes)  R1, R3, D2(B2)   (register-range + disp)
        //   e.g.  stmg r6, r15, 48(r15) / lmg r6, r15, 160(r15)
        // --------------------------------------------------------------
        case IF_RSY_A:
            imm = emitGetInsSC(id);
            emitDispReg(id->idReg1(), EA_8BYTE, true);   // first register in range
            emitDispReg(id->idReg2(), EA_8BYTE, true);   // last  register in range
            printf("%d(", (int)imm);
            emitDispReg(id->idReg3(), EA_8BYTE, false);  // base register
            printf(")");
            break;

        default:
            break;
    }

#ifdef DEBUG
    if (id->idIsLclVar())
    {
        printf("\t// ");
        emitDispFrameRef(id->idAddr()->iiaLclVar.lvaVarNum(), id->idAddr()->iiaLclVar.lvaOffset(),
                         id->idDebugOnlyInfo()->idVarRefOffs, asmfm);
        if (id->idIsLclVarPair())
        {
            printf(", ");
            emitLclVarAddr* iiaLclVar2 = emitGetLclVarPairLclVar2(id);
            emitDispFrameRef(iiaLclVar2->lvaVarNum(), iiaLclVar2->lvaOffset(), id->idDebugOnlyInfo()->idVarRefOffs2,
                             asmfm);
        }
    }
#endif

    printf("\n");
}

/*****************************************************************************
 *
 *  Display a stack frame reference.
 */

void emitter::emitDispFrameRef(int varx, int disp, int offs, bool asmfm)
{
#ifdef DEBUG
    printf("[");

    if (varx < 0)
        printf("TEMP_%02u", -varx);
    else
        emitComp->gtDispLclVar(+varx, false);

    if (disp < 0)
        printf("-0x%02x", -disp);
    else if (disp > 0)
        printf("+0x%02x", +disp);

    printf("]");

    if ((varx >= 0) && emitComp->opts.varNames && (((IL_OFFSET)offs) != BAD_IL_OFFSET))
    {
        const char* varName = emitComp->compLocalVarName(varx, offs);

        if (varName)
        {
            printf("'%s", varName);

            if (disp < 0)
                printf("-%d", -disp);
            else if (disp > 0)
                printf("+%d", +disp);

            printf("'");
        }
    }
#endif
}

// Generate code for a load or store operation with a potentially complex addressing mode
// This method handles the case of a GT_IND with contained GT_LEA op1 of the x86 form [base + index*scale + offset]
//
void emitter::emitInsLoadStoreOp(instruction ins, emitAttr attr, regNumber dataReg, GenTreeIndir* indir)
{
    GenTree* addr = indir->Addr();

    if (addr->isContained())
    {
        assert(addr->OperIs(GT_LCL_ADDR, GT_LEA) || (addr->IsIconHandle(GTF_ICON_TLS_HDL)));

        int   offset = 0;
        DWORD lsl    = 0;

        if (addr->OperGet() == GT_LEA)
        {
            offset = addr->AsAddrMode()->Offset();
        }

        GenTree* memBase = indir->Base();

        if (indir->HasIndex())
        {
            GenTree*  index    = indir->Index();
            unsigned  scale    = indir->Scale();
            regNumber baseReg  = memBase->GetRegNum();
            regNumber indexReg = index->GetRegNum();
            if (scale == 0)
            {
                scale = 1;
            }

            noway_assert(emitIns_valid_indexed_ldst(ins, offset, scale));
            assert(baseReg != REG_R0);
            assert(indexReg != REG_R0);
            emitIns_R_R_R_I(ins, attr, dataReg, baseReg, indexReg, offset);
        }
        else // no Index register
        {
            if (addr->OperIs(GT_LCL_ADDR))
            {
                GenTreeLclVarCommon* varNode = addr->AsLclVarCommon();
                unsigned             lclNum  = varNode->GetLclNum();
                unsigned             offset  = varNode->GetLclOffs();
                if (emitInsIsStore(ins))
                {
                    emitIns_S_R(ins, attr, dataReg, lclNum, offset);
                }
                else
                {
                    emitIns_R_S(ins, attr, dataReg, lclNum, offset);
                }
            }
            else if (emitIns_valid_imm_for_ldst_offset(offset, emitTypeSize(indir->TypeGet())))
            {
                // Then load/store dataReg from/to [memBase + offset]
                emitIns_R_R_I(ins, attr, dataReg, memBase->GetRegNum(), offset);
            }
            else
            {
                // We require a tmpReg to hold the offset
                regNumber tmpReg = codeGen->internalRegisters.GetSingle(indir);

                // First load/store tmpReg with the large offset constant
                codeGen->instGen_Set_Reg_To_Imm(EA_PTRSIZE, tmpReg, offset);

                // Then load/store dataReg from/to [memBase + tmpReg]
                emitIns_R_R_R(INS_agrk, EA_PTRSIZE, tmpReg, tmpReg, memBase->GetRegNum());
                emitIns_R_R_I(ins, attr, dataReg, tmpReg, 0);
            }
        }
    }
    else // addr is not contained, so we evaluate it into a register
    {
#ifdef DEBUG
        if (addr->OperIs(GT_LCL_ADDR))
        {
            // If the local var is a gcref or byref, the local var better be untracked, because we have
            // no logic here to track local variable lifetime changes, like we do in the contained case
            // above. E.g., for a `str r0,[r1]` for byref `r1` to local `V01`, we won't store the local
            // `V01` and so the emitter can't update the GC lifetime for `V01` if this is a variable birth.
            LclVarDsc* varDsc = emitComp->lvaGetDesc(addr->AsLclVarCommon());
            assert(!varDsc->lvTracked);
        }
#endif // DEBUG
        if (addr->OperIs(GT_LCL_ADDR))
        {
            GenTreeLclVarCommon* varNode = addr->AsLclVarCommon();
            unsigned             lclNum  = varNode->GetLclNum();
            unsigned             offset  = varNode->GetLclOffs();
            if (emitInsIsStore(ins))
                emitIns_S_R(ins, attr, dataReg, lclNum, offset);
            else
                emitIns_R_S(ins, attr, dataReg, lclNum, offset);
        }
        else
        {
        // Then load/store dataReg from/to [addrReg]
        emitIns_R_R_I(ins, attr, dataReg, addr->GetRegNum(), 0);
        }
    }
}

// The callee must call genConsumeReg() for any non-contained srcs
// and genProduceReg() for any non-contained dsts.

regNumber emitter::emitInsBinary(instruction ins, emitAttr attr, GenTree* dst, GenTree* src)
{
    // dst can only be a reg
    assert(!dst->isContained());

    // src can be immed or reg
    assert(!src->isContained() || src->isContainedIntOrIImmed());

    // find immed (if any) - it cannot be a dst
    GenTreeIntConCommon* intConst = nullptr;
    if (src->isContainedIntOrIImmed())
    {
        intConst = src->AsIntConCommon();
    }

    if (intConst)
    {
        emitIns_R_I(ins, attr, dst->GetRegNum(), intConst->IconValue());
        return dst->GetRegNum();
    }
    else
    {
        emitIns_R_R(ins, attr, dst->GetRegNum(), src->GetRegNum());
        return dst->GetRegNum();
    }
}

// The callee must call genConsumeReg() for any non-contained srcs
// and genProduceReg() for any non-contained dsts.

regNumber emitter::emitInsTernary(instruction ins, emitAttr attr, GenTree* dst, GenTree* src1, GenTree* src2)
{
    // dst can only be a reg
    assert(!dst->isContained());

    // find immed (if any) - it cannot be a dst
    // Only one src can be an int.
    GenTreeIntConCommon* intConst  = nullptr;
    GenTree*             nonIntReg = nullptr;

    if (varTypeIsFloating(dst))
    {
        // src1 can only be a reg
        assert(!src1->isContained());
        // src2 can only be a reg
        assert(!src2->isContained());
    }
    else // not floating point
    {
        // src2 can be immed or reg
        assert(!src2->isContained() || src2->isContainedIntOrIImmed());

        // Check src2 first as we can always allow it to be a contained immediate
        if (src2->isContainedIntOrIImmed())
        {
            intConst  = src2->AsIntConCommon();
            nonIntReg = src1;
        }
        // Only for commutative operations do we check src1 and allow it to be a contained immediate
        else if (dst->OperIsCommutative())
        {
            // src1 can be immed or reg
            assert(!src1->isContained() || src1->isContainedIntOrIImmed());

            // Check src1 and allow it to be a contained immediate
            if (src1->isContainedIntOrIImmed())
            {
                assert(!src2->isContainedIntOrIImmed());
                intConst  = src1->AsIntConCommon();
                nonIntReg = src2;
            }
        }
        else
        {
            // src1 can only be a reg
            assert(!src1->isContained());
        }
    }

    bool isMulOverflow = false;
    if (dst->gtOverflowEx())
    {
/*
        if ((ins == INS_add) || (ins == INS_adds))
        {
            ins = INS_adds;
        }
        else if ((ins == INS_sub) || (ins == INS_subs))
        {
            ins = INS_subs;
        }
*/
        if (ins == INS_mul)
        {
            isMulOverflow = true;
            assert(intConst == nullptr); // overflow format doesn't support an int constant operand
        }
        else
        {
            assert(!"Invalid ins for overflow check");
        }
    }

    if (intConst != nullptr)
    {
        emitIns_R_R_I(ins, attr, dst->GetRegNum(), nonIntReg->GetRegNum(), intConst->IconValue());
    }
    else
    {
            // We can just multiply.
            if (dst->gtType == TYP_FLOAT || dst->gtType == TYP_DOUBLE)
            {
                emitIns_R_R(ins, attr, src1->GetRegNum(), src2->GetRegNum());
            }
            else
            {
                emitIns_R_R_R(ins, attr, dst->GetRegNum(), src1->GetRegNum(), src2->GetRegNum());
            }

    }

    if (dst->gtOverflowEx())
    {
        assert(!varTypeIsFloating(dst));
        codeGen->genCheckOverflow(dst);
    }

    return dst->GetRegNum();
}

#if defined(DEBUG) || defined(LATE_DISASM)

void emitter::getMemoryOperation(instrDesc* id, unsigned* pMemAccessKind, bool* pIsLocalAccess)
{
    //_ASSERTE(!"NYI");
    unsigned    memAccessKind = PERFSCORE_MEMORY_NONE;
    bool        isLocalAccess = false;
    *pMemAccessKind = memAccessKind;
    *pIsLocalAccess = isLocalAccess;
}

//----------------------------------------------------------------------------------------
// getInsExecutionCharacteristics:
//    Returns the current instruction execution characteristics
//
// Arguments:
//    id  - The current instruction descriptor to be evaluated
//
// Return Value:
//    A struct containing the current instruction execution characteristics
//
//
emitter::insExecutionCharacteristics emitter::getInsExecutionCharacteristics(instrDesc* id)
{
    //_ASSERTE(!"NYI");
    insExecutionCharacteristics result;
    instruction                 ins    = id->idIns();
    insFormat                   insFmt = id->idInsFmt();

    unsigned memAccessKind;
    bool     isLocalAccess;
    getMemoryOperation(id, &memAccessKind, &isLocalAccess);

    result.insThroughput = PERFSCORE_THROUGHPUT_ILLEGAL;
    result.insLatency    = PERFSCORE_LATENCY_ILLEGAL;

    result.insThroughput = PERFSCORE_THROUGHPUT_1C;
    result.insLatency    = PERFSCORE_LATENCY_1C;
    return result;

}

#endif // defined(DEBUG) || defined(LATE_DISASM)

//------------------------------------------------------------------------
// IsMovInstruction: Determines whether a give instruction is a move instruction
//
// Arguments:
//    ins       -- The instruction being checked
//
bool emitter::IsMovInstruction(instruction ins)
{
    switch (ins)
    {
        case INS_lgr:
        case INS_ldgr:
        case INS_lgdr:
        case INS_ler:
        case INS_ldr:
        {
            return true;
        }

        default:
        {
            return false;
        }
    }
}

//----------------------------------------------------------------------------------------
// IsRedundantMov:
//    Check if the current copy  is redundant and can be omitted.
//
//    1. Move to same register
//       copy is redundant when it moves a register to itself
//       lgr Rx Rx
// Arguments:
//    ins  - The current instruction
//    size - Operand size of current instruction
//    dst  - The current destination
//    src  - The current source
// canSkip - The move can be skipped as it doesn't represent special semantics
//
// Return Value:
//    true if current copy can be omitted.

bool emitter::IsRedundantMov(instruction ins, emitAttr size, regNumber dst, regNumber src, bool canSkip)
{
    assert(IsMovInstruction(ins));
    if (dst != src)
    {
        return false;
    }

    return canSkip || emitComp->opts.OptimizationEnabled();
}


#if defined(FEATURE_SIMD)
//-----------------------------------------------------------------------------------
// emitStoreSimd12ToLclOffset: store SIMD12 value from dataReg to varNum+offset.
//
// Arguments:
//     varNum         - the variable on the stack to use as a base;
//     offset         - the offset from the varNum;
//     dataReg        - the src reg with SIMD12 value;
//     tmpRegProvider - a tree to grab a tmp reg from if needed.
//
void emitter::emitStoreSimd12ToLclOffset(unsigned varNum, unsigned offset, regNumber dataReg, GenTree* tmpRegProvider)
{
    _ASSERTE(!"NYI");
}
#endif // FEATURE_SIMD

#endif // defined(TARGET_S390X)
