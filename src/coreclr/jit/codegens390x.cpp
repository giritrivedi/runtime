// Licensed to the .NET Foundation under one or more agreements.
// The .NET Foundation licenses this file to you under the MIT license.

/*XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XX                                                                           XX
XX                        S390X Code Generator Common Code               XX
XX                                                                           XX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
*/
#include "jitpch.h"
#ifdef _MSC_VER
#pragma hdrstop
#endif

#ifdef TARGET_S390X // This file is ONLY used for S390X architecture

#include "codegen.h"
#include "lower.h"
#include "gcinfo.h"
#include "emit.h"
#include "patchpointinfo.h"

/***********************************************************************************
 *
 * Generate code to set a register 'targetReg' of type 'targetType' to the constant
 * specified by the constant (GT_CNS_INT or GT_CNS_DBL) in 'tree'. This does not call
 * genProduceReg() on the target register.
 */
void CodeGen::genSetRegToConst(regNumber targetReg, var_types targetType, GenTree* tree)
{
    switch (tree->gtOper)
    {
        case GT_CNS_INT:
        {
            GenTreeIntCon* con    = tree->AsIntCon();
            ssize_t        cnsVal = con->IconValue();

            emitAttr attr = emitActualTypeSize(targetType);
            // TODO-CQ: Currently we cannot do this for all handles because of
            // https://github.com/dotnet/runtime/issues/60712
          //  if (con->ImmedValNeedsReloc(compiler))
          //  { 
          //      attr = EA_SET_FLG(attr, EA_CNS_RELOC_FLG);
          //      if (tree->IsTlsIconHandle())
          //      {
          //          // no need to generate because we generate it as part of GT_CALL
          //          break;
          //      }
          //  }

          //  if (targetType == TYP_BYREF)
          //  {
          //      attr = EA_SET_FLG(attr, EA_BYREF_FLG);
          //  }


            instGen_Set_Reg_To_Imm(attr, targetReg, cnsVal,
                                   INS_FLAGS_DONT_CARE DEBUGARG(con->gtTargetHandle) DEBUGARG(con->gtFlags));
            regSet.verifyRegUsed(targetReg);
        }
        break;
	
        case GT_CNS_DBL:
        {
            emitter*  emit       = GetEmitter();
            regNumber tmpReg     = internalRegisters.GetSingle(tree);
            int64_t bits;

            if (targetType == TYP_FLOAT)
            {
                float constValue = (float)tree->AsDblCon()->DconValue();
                bits = (uint64_t)*reinterpret_cast<uint32_t*>(&constValue) << 32;
            }
            else
            {
                double constValue = tree->AsDblCon()->DconValue();
                bits = *reinterpret_cast<int64_t*>(&constValue);
            }
            instGen_Set_Reg_To_Imm(EA_8BYTE, tmpReg, bits);
            emit->emitIns_R_R(INS_ldgr, EA_8BYTE, targetReg, tmpReg);
            regSet.verifyRegUsed(targetReg);
        }
        break;
        default:
		unreached();
    }
}

//------------------------------------------------------------------------
// genCodeForStoreLclVar: Produce code for a GT_STORE_LCL_VAR node.
//
// Arguments:
//    lclNode - the GT_STORE_LCL_VAR node
//
void CodeGen::genCodeForStoreLclVar(GenTreeLclVar* lclNode)
{
    GenTree* data = lclNode->gtOp1;
    LclVarDsc* varDsc = compiler->lvaGetDesc(lclNode);
#if 0
    // Stores from a multi-reg source are handled separately.
    if (data->gtSkipReloadOrCopy()->IsMultiRegNode())
    {
        genMultiRegStoreToLocal(lclNode);
        return;
    }

    if (lclNode->IsMultiReg())
    {
        // This is the case of storing to a multi-reg HFA local from a fixed-size SIMD type.
        assert(varTypeIsSIMD(data) && varDsc->lvIsHfa() && (varDsc->GetHfaType() == TYP_FLOAT));
        regNumber    operandReg = genConsumeReg(data);
        unsigned int regCount   = varDsc->lvFieldCnt;
        for (unsigned i = 0; i < regCount; ++i)
        {
            regNumber varReg = lclNode->GetRegByIndex(i);
            assert(varReg != REG_NA);
            unsigned   fieldLclNum = varDsc->lvFieldLclStart + i;
            LclVarDsc* fieldVarDsc = compiler->lvaGetDesc(fieldLclNum);
            assert(fieldVarDsc->TypeGet() == TYP_FLOAT);
            GetEmitter()->emitIns_R_R_I(INS_dup, emitTypeSize(TYP_FLOAT), varReg, operandReg, i);
        }
        genProduceReg(lclNode);
    }
    else
    {
#endif
        regNumber targetReg = lclNode->GetRegNum();
        emitter*  emit      = GetEmitter();

        unsigned  varNum     = lclNode->GetLclNum();
        var_types targetType = varDsc->GetRegisterType(lclNode);

#ifdef FEATURE_SIMD
        // storing of TYP_SIMD12 (i.e. Vector3) field
        if (targetType == TYP_SIMD12)
        {
            genStoreLclTypeSimd12(lclNode);
            return;
        }
#endif // FEATURE_SIMD

        genConsumeRegs(data);

        regNumber dataReg = REG_NA;
#if 0
        if (data->isContained())
        {
            // This is only possible for a zero-init or bitcast.
            const bool zeroInit = (data->IsIntegralConst(0) || data->IsVectorZero());
            assert(zeroInit || data->OperIs(GT_BITCAST));

            if (zeroInit && varTypeIsSIMD(targetType))
            {
                if (targetReg != REG_NA)
                {
                    emit->emitIns_R_I(INS_movi, emitActualTypeSize(targetType), targetReg, 0x00, INS_OPTS_16B);
                }
                else
                {
                    if (targetType == TYP_SIMD16)
                    {
                        GetEmitter()->emitIns_S_S_R_R(INS_stp, EA_8BYTE, EA_8BYTE, REG_ZR, REG_ZR, varNum, 0);
                    }
                    else
                    {
                        assert(targetType == TYP_SIMD8);
                        GetEmitter()->emitIns_S_R(INS_str, EA_8BYTE, REG_ZR, varNum, 0);
                    }
                }
		 genUpdateLifeStore(lclNode, targetReg, varDsc);
                return;
            }
            if (zeroInit)
            {
                dataReg = REG_ZR;
            }
            else
            {
                const GenTree* bitcastSrc = data->AsUnOp()->gtGetOp1();
                assert(!bitcastSrc->isContained());
                dataReg = bitcastSrc->GetRegNum();
            }
        }
        else
        {
#endif
            assert(!data->isContained());
            dataReg = data->GetRegNum();
#if 0
        }
#endif
        assert(dataReg != REG_NA);

        if (targetReg == REG_NA) // store into stack based LclVar
        {
            inst_set_SV_var(lclNode);

            instruction ins  = ins_StoreFromSrc(dataReg, targetType);
            emitAttr    attr = emitActualTypeSize(targetType);

            emit->emitIns_S_R(ins, attr, dataReg, varNum, /* offset */ 0);
        }
        else // store into register (i.e move into register)
        {
            // Assign into targetReg when dataReg (from op1) is not the same register
            // Only zero/sign extend if we are using general registers.
            if (varTypeIsIntegral(targetType) && emit->isGeneralRegister(targetReg) && emit->isGeneralRegister(dataReg))
            {
                // We use 'emitActualTypeSize' as the instructions require 8BYTE or 4BYTE.
                inst_Mov_Extend(targetType, /* srcInReg */ true, targetReg, dataReg, /* canSkip */ true,
                                emitActualTypeSize(targetType));
            }
            else if (TargetOS::IsUnix && data->IsIconHandle(GTF_ICON_TLS_HDL))
            {
                assert(data->AsIntCon()->IconValue() == 0);
                emitAttr attr = emitActualTypeSize(targetType);
                // On non-windows, need to load the address from system register.
		//emit->emitIns_R(INS_mrs_tpid0, attr, targetReg);
            }
            else
            {
                inst_Mov(targetType, targetReg, dataReg, /* canSkip */ true);
            }
        }
        genUpdateLifeStore(lclNode, targetReg, varDsc);
#if 0
    }
#endif
}

//------------------------------------------------------------------------
// genCodeForStoreLclFld: Produce code for a GT_STORE_LCL_FLD node.
//
// Arguments:
//    tree - the GT_STORE_LCL_FLD node
//
void CodeGen::genCodeForStoreLclFld(GenTreeLclFld* tree)
{
    var_types targetType = tree->TypeGet();
    emitter*  emit       = GetEmitter();
    noway_assert(targetType != TYP_STRUCT);

    unsigned offset = tree->GetLclOffs();

    noway_assert(tree->GetRegNum() == REG_NA);

    unsigned   varNum = tree->GetLclNum();
    LclVarDsc* varDsc = compiler->lvaGetDesc(varNum);

    GenTree* data = tree->gtOp1;
    genConsumeRegs(data);

    regNumber dataReg = data->GetRegNum();
    assert(dataReg != REG_NA);

    instruction ins  = ins_StoreFromSrc(dataReg, targetType);
    emitAttr    attr = emitActualTypeSize(targetType);

    emit->emitIns_S_R(ins, attr, dataReg, varNum, offset);

    genUpdateLife(tree);
    varDsc->SetRegNum(REG_STK);
}

//------------------------------------------------------------------------
// genCodeForLclVar: Produce code for a GT_LCL_VAR node.
//
// Arguments:
//    tree - the GT_LCL_VAR node
//
void CodeGen::genCodeForLclVar(GenTreeLclVar* tree)
{

    unsigned   varNum     = tree->GetLclNum();
    LclVarDsc* varDsc     = compiler->lvaGetDesc(varNum);
    var_types  targetType = varDsc->GetRegisterType(tree);

    bool isRegCandidate = varDsc->lvIsRegCandidate();

    // lcl_vars are not defs
    assert((tree->gtFlags & GTF_VAR_DEF) == 0);

    // If this is a register candidate that has been spilled, genConsumeReg() will
    // reload it at the point of use.  Otherwise, if it's not in a register, we load it here.
                                   
    if (!isRegCandidate && !tree->IsMultiReg() && !(tree->gtFlags & GTF_SPILLED))
    {                              
        // targetType must be a normal scalar type and not a TYP_STRUCT
        assert(targetType != TYP_STRUCT);

        if (varDsc->lvIsParam && !varDsc->lvIsRegArg)
        {
            targetType = varDsc->GetStackSlotHomeType();
        }

        instruction ins  = ins_Load(targetType);
        emitAttr    attr = emitActualTypeSize(targetType);

        // s390x is big-endian: when a wider local is read as a narrower type (e.g. a LONG local
        // narrowed to INT by optNarrowTree), the low-order bytes are at the end of the slot.
        unsigned offs = 0;
        if ((varDsc->TypeGet() != TYP_STRUCT) && (genTypeSize(targetType) < genTypeSize(varDsc->TypeGet())))
        {
            offs = genTypeSize(varDsc->TypeGet()) - genTypeSize(targetType);
        }

        emitter* emit = GetEmitter();
        emit->emitIns_R_S(ins, attr, tree->GetRegNum(), varNum, offs);
        genProduceReg(tree);
    }
}
void CodeGen::genCodeForNegNot(GenTree* tree)
{
    assert(tree->OperIs(GT_NEG, GT_NOT));

    regNumber targetReg  = tree->GetRegNum();
    GenTree*  operand    = tree->gtGetOp1();

    assert(operand->isUsedFromReg());
    regNumber operandReg = genConsumeReg(operand);

    var_types type = tree->TypeGet();
    emitAttr  attr = emitActualTypeSize(type);

    instruction ins = genGetInsForOper(tree);

    if (tree->OperIs(GT_NEG))
    {
        GetEmitter()->emitIns_R_R(ins, attr, targetReg, operandReg);
    }
    else
    {
        assert(!varTypeIsFloating(type));
        GetEmitter()->emitIns_R_R_R(ins, attr, targetReg, operandReg, operandReg);
    }

    genProduceReg(tree);
}
//------------------------------------------------------------------------
// genCodeForDivMod: Produce code for a GT_DIV/GT_UDIV/GT_MOD/GT_UMOD node.
//
// Arguments:
//    tree - the node
//
void CodeGen::genCodeForDivMod(GenTreeOp* tree)
{
    assert(tree->OperIs(GT_DIV, GT_UDIV, GT_MOD, GT_UMOD));

    emitter*  emit       = GetEmitter();
    emitAttr  attr       = emitActualTypeSize(tree);
    regNumber targetReg  = tree->GetRegNum();
    GenTree*  src1       = tree->gtGetOp1();
    GenTree*  src2       = tree->gtGetOp2();
    regNumber divisorReg = src2->GetRegNum();

    // Fixed even/odd pair
    regNumber dividendEven = REG_R0;
    regNumber dividendOdd  = REG_R1;

    noway_assert(targetReg != REG_NA);

    genConsumeOperands(tree);

    instruction ins = genGetInsForOper(tree);

    if (ins == INS_dr)
    {
        // 32-bit signed: load into even, SRDA to sign-extend
        emit->emitIns_R_R(INS_lgfr,  EA_8BYTE, dividendEven,  src1->GetRegNum());
        emit->emitIns_R_I(INS_srda, EA_8BYTE, dividendEven, 32);
    }
    else if (ins == INS_dsgr)
    {
        emit->emitIns_R_R(INS_lgr, EA_8BYTE, dividendOdd, src1->GetRegNum());
    }
    else if(ins == INS_dlr)
    {
        emit->emitIns_R_R(INS_llgfr,  EA_8BYTE, dividendEven,  src1->GetRegNum());
        emit->emitIns_R_I(INS_srdl, EA_8BYTE, dividendEven, 32);
    }
    else
    {
        emit->emitIns_R_I(INS_lgfi, EA_8BYTE, dividendEven, 0);
        emit->emitIns_R_R(INS_lgr,  attr,     dividendOdd,  src1->GetRegNum());
    }

    emit->emitIns_R_R(ins, attr, dividendEven, divisorReg);

    regNumber resultReg    = tree->OperIs(GT_DIV, GT_UDIV) ? dividendOdd : dividendEven;

    if (targetReg != resultReg)
    {
        if (attr == EA_4BYTE)
        {
            emit->emitIns_R_R(INS_lgfr, EA_8BYTE, targetReg, resultReg);
        }
        else
        {
            emit->emitIns_R_R(INS_lgr, EA_8BYTE, targetReg, resultReg);
        }
    }

    genProduceReg(tree);
}
//------------------------------------------------------------------------
// genCodeForTreeNode Generate code for a single node in the tree.
//
// Preconditions:
//    All operands have been evaluated.
//
void CodeGen::genCodeForTreeNode(GenTree* treeNode)
{

    regNumber targetReg  = treeNode->GetRegNum();
    var_types targetType = treeNode->TypeGet();
    emitter*  emit       = GetEmitter();

#ifdef DEBUG
    // Validate that all the operands for the current node are consumed in order.
    // This is important because LSRA ensures that any necessary copies will be
    // handled correctly.
    lastConsumedNode = nullptr;
    if (compiler->verbose)
    {
        unsigned seqNum = treeNode->gtSeqNum; // Useful for setting a conditional break in Visual Studio
        compiler->gtDispLIRNode(treeNode, "Generating: ");
    }
#endif // DEBUG

    // Is this a node whose value is already in a register?  LSRA denotes this by
    // setting the GTF_REUSE_REG_VAL flag.
    if (treeNode->IsReuseRegVal())
    {
        genCodeForReuseVal(treeNode);
        return;
    }

    // contained nodes are part of their parents for codegen purposes
    // ex : immediates, most LEAs
    if (treeNode->isContained())
    {
        return;
    }

    switch (treeNode->gtOper)
    {
//        case GT_START_NONGC:
//            GetEmitter()->emitDisableGC();
//            break;
//
//        case GT_START_PREEMPTGC:
//            // Kill callee saves GC registers, and create a label
//            // so that information gets propagated to the emitter.
//            gcInfo.gcMarkRegSetNpt(RBM_INT_CALLEE_SAVED);
//            genDefineTempLabel(genCreateTempLabel());
//            break;
//
//        case GT_PROF_HOOK:
//            // We should be seeing this only if profiler hook is needed
//            noway_assert(compiler->compIsProfilerHookNeeded());

#ifdef PROFILING_SUPPORTED
            // Right now this node is used only for tail calls. In future if
            // we intend to use it for Enter or Leave hooks, add a data member
            // to this node indicating the kind of profiler hook. For example,
            // helper number can be used.
            genProfilingLeaveCallback(CORINFO_HELP_PROF_FCN_TAILCALL);
#endif // PROFILING_SUPPORTED
            break;

        case GT_LCLHEAP:
            genLclHeap(treeNode);
            break;

        case GT_CNS_INT:
        case GT_CNS_DBL:
//        case GT_CNS_VEC:
//        case GT_CNS_MSK:
            genSetRegToConst(targetReg, targetType, treeNode);
            genProduceReg(treeNode);
            break;

        case GT_NOT:
        case GT_NEG:
            genCodeForNegNot(treeNode);
            break;

#if defined(TARGET_ARM64)
        case GT_BSWAP:
        case GT_BSWAP16:
            genCodeForBswap(treeNode);
            break;
#endif // defined(TARGET_ARM64)

        case GT_DIV:
            if (varTypeIsFloating(treeNode->TypeGet()))
            {
                genConsumeOperands(treeNode->AsOp());
                genCodeForBinary(treeNode->AsOp());
                break;
            }
            FALLTHROUGH;
        case GT_MOD:
        case GT_UMOD:
        case GT_UDIV:
            genCodeForDivMod(treeNode->AsOp());
            break;

        case GT_OR:
        case GT_XOR:
        case GT_AND:
        case GT_AND_NOT:
            assert(varTypeIsIntegralOrI(treeNode));

            FALLTHROUGH;

#if !defined(TARGET_64BIT)
        case GT_ADD_LO:
        case GT_ADD_HI:
        case GT_SUB_LO:
        case GT_SUB_HI:
#endif // !defined(TARGET_64BIT)

        case GT_ADD:
        case GT_SUB:
        case GT_MUL:
            genConsumeOperands(treeNode->AsOp());
            genCodeForBinary(treeNode->AsOp());
            break;

        case GT_LSH:
        case GT_RSH:
        case GT_RSZ:
        case GT_ROL:
        //case GT_ROR: only ROL on s390x
            genCodeForShift(treeNode);
            break;

        case GT_CAST:
            genCodeForCast(treeNode->AsOp());
            break;

        case GT_BITCAST:
            genCodeForBitCast(treeNode->AsOp());
            break;

        case GT_LCL_ADDR:
            genCodeForLclAddr(treeNode->AsLclFld());
            break;

        case GT_LCL_FLD:
            genCodeForLclFld(treeNode->AsLclFld());
            break;

        case GT_LCL_VAR:
            genCodeForLclVar(treeNode->AsLclVar());
            break;

        case GT_STORE_LCL_FLD:
            genCodeForStoreLclFld(treeNode->AsLclFld());
            break;

        case GT_STORE_LCL_VAR:
            genCodeForStoreLclVar(treeNode->AsLclVar());
            break;

        case GT_RETFILT:
        case GT_RETURN:
            genReturn(treeNode);
            break;

#ifdef SWIFT_SUPPORT
        case GT_SWIFT_ERROR_RET:
            genSwiftErrorReturn(treeNode);
            break;
#endif // SWIFT_SUPPORT

        case GT_LEA:
            // If we are here, it is the case where there is an LEA that cannot be folded into a parent instruction.
            genLeaInstruction(treeNode->AsAddrMode());
            break;

        case GT_INDEX_ADDR:
            genCodeForIndexAddr(treeNode->AsIndexAddr());
            break;

        case GT_IND:
            genCodeForIndir(treeNode->AsIndir());
            break;

        //case GT_MUL_LONG:
        //    genCodeForMulLong(treeNode->AsOp());
        //    break;

        case GT_JMP:
            genJmpPlaceArgs(treeNode);
            break;

       // case GT_CKFINITE:
       //     genCkfinite(treeNode);
       //     break;

        case GT_INTRINSIC:
            genIntrinsic(treeNode->AsIntrinsic());
            break;

#ifdef FEATURE_HW_INTRINSICS
        case GT_HWINTRINSIC:
            genHWIntrinsic(treeNode->AsHWIntrinsic());
            break;
#endif // FEATURE_HW_INTRINSICS

        case GT_EQ:
        case GT_NE:
        case GT_LT:
        case GT_LE:
        case GT_GE:
        case GT_GT:
        case GT_TEST_NE:
        case GT_TEST_EQ:
        case GT_CMP:
        case GT_TEST:
            genConsumeOperands(treeNode->AsOp());
            genCodeForCompare(treeNode->AsOp());
            break;


        case GT_JTRUE:
            genCodeForJTrue(treeNode->AsOp());
            break;

        case GT_JCC:
            genCodeForJcc(treeNode->AsCC());
            break;

        case GT_SETCC:
            genCodeForSetcc(treeNode->AsCC());
            break;
//
//        case GT_RETURNTRAP:
//            genCodeForReturnTrap(treeNode->AsOp());
//            break;

        case GT_STOREIND:
            genCodeForStoreInd(treeNode->AsStoreInd());
            break;

        case GT_COPY:
            // This is handled at the time we call genConsumeReg() on the GT_COPY
            break;

//        case GT_FIELD_LIST:
//            // Should always be marked contained.
//            assert(!"LIST, FIELD_LIST nodes should always be marked contained.");
//            break;
//
        case GT_PUTARG_STK:
            genPutArgStk(treeNode->AsPutArgStk());
            break;

        case GT_PUTARG_REG:
            genPutArgReg(treeNode->AsOp());
            break;
//
//        case GT_PUTARG_SPLIT:
//            genPutArgSplit(treeNode->AsPutArgSplit());
//            break;
//
        case GT_CALL:
            genCall(treeNode->AsCall());
            break;

        case GT_MEMORYBARRIER:
        {
            CodeGen::BarrierKind barrierKind =
                treeNode->gtFlags & GTF_MEMORYBARRIER_LOAD ? BARRIER_LOAD_ONLY : BARRIER_FULL;
            instGen_MemoryBarrier(barrierKind);
            break;
        }
#ifdef TARGET_ARM64
        case GT_XCHG:
        case GT_XORR:
        case GT_XAND:
        case GT_XADD:
            genLockedInstructions(treeNode->AsOp());
            break;

        case GT_CMPXCHG:
            genCodeForCmpXchg(treeNode->AsCmpXchg());
            break;
#endif // TARGET_ARM64

#ifdef SWIFT_SUPPORT
        case GT_SWIFT_ERROR:
            genCodeForSwiftErrorReg(treeNode);
            break;
#endif // SWIFT_SUPPORT

        case GT_RELOAD:
            break;

        case GT_NOP:
            break;

        case GT_KEEPALIVE:
            if (treeNode->AsOp()->gtOp1->isContained())
            {
                genUpdateLife(treeNode->AsOp()->gtOp1);
            }
            else
            {
                genConsumeReg(treeNode->AsOp()->gtOp1);
            }
            break;

        case GT_NO_OP:
            instGen(INS_nop);
            break;

//        case GT_BOUNDS_CHECK:
//            genRangeCheck(treeNode);
//            break;
//
//        case GT_PHYSREG:
//            genCodeForPhysReg(treeNode->AsPhysReg());
//            break;

        case GT_NULLCHECK:
            genCodeForNullCheck(treeNode->AsIndir());
            break;
//
//        case GT_CATCH_ARG:
//
//            noway_assert(handlerGetsXcptnObj(compiler->compCurBB->bbCatchTyp));
//
//            /* Catch arguments get passed in a register. genCodeForBBlist()
//               would have marked it as holding a GC object, but not used. */
//
//            noway_assert(gcInfo.gcRegGCrefSetCur & RBM_EXCEPTION_OBJECT);
//            genConsumeReg(treeNode);
//            break;
//
        case GT_PINVOKE_PROLOG:
            noway_assert(((gcInfo.gcRegGCrefSetCur | gcInfo.gcRegByrefSetCur) &
                          ~fullIntArgRegMask(compiler->info.compCallConv)) == 0);

#ifdef PSEUDORANDOM_NOP_INSERTION
            // the runtime side requires the codegen here to be consistent
            emit->emitDisableRandomNops();
#endif // PSEUDORANDOM_NOP_INSERTION
            break;

        case GT_LABEL:
            genPendingCallLabel = genCreateTempLabel();
            emit->emitIns_R_L(INS_larl, EA_PTRSIZE, genPendingCallLabel, targetReg);
            break;

        case GT_STORE_BLK:
            genCodeForStoreBlk(treeNode->AsBlk());
            break;

//        case GT_JMPTABLE:
//            genJumpTable(treeNode);
//            break;
//
//        case GT_SWITCH_TABLE:
//            genTableBasedSwitch(treeNode);
//            break;
//
//        case GT_IL_OFFSET:
//            // Do nothing; these nodes are simply markers for debug info.
//            break;
//
//        default:
//        {
//            unreached();
//        }
//        break;
    }

}

//---------------------------------------------------------------------
// genSetGSSecurityCookie: Set the "GS" security cookie in the prolog.
//
// Arguments:
//     initReg        - register to use as a scratch register
//     pInitRegZeroed - OUT parameter. *pInitRegZeroed is set to 'false' if and only if
//                      this call sets 'initReg' to a non-zero value.
//
// Return Value:
//     None
//
void CodeGen::genSetGSSecurityCookie(regNumber initReg, bool* pInitRegZeroed)
{
    if (!compiler->getNeedsGSSecurityCookie())
    {
        return;
    }
    // TODO-S390X: Implement GS security cookie setup

    JITDUMP("TODO-S390X: genSetGSSecurityCookie not implemented, GS cookie slot V%02u is not initialized\n", compiler->lvaGSSecurityCookie);
    return;
}
    
    
//------------------------------------------------------------------------
// genEmitGSCookieCheck: Generate code to check that the GS cookie
// wasn't thrashed by a buffer overrun.
//
void CodeGen::genEmitGSCookieCheck(bool pushReg)
{
    if (!compiler->getNeedsGSSecurityCookie())
    {
        return;
    }
    // TODO-S390X: Implement GS security cookie check
    JITDUMP("TODO-S390X: genEmitGSCookieCheck not implemented, GS cookie V%02u is not checked\n", compiler->lvaGSSecurityCookie);
    return;
}

// fiebra/fidbra M3. Scalar M4 is fixed at 4 (no inexact).
static const ssize_t S390X_BFP_ROUND_TIES_TO_EVEN = 4; // Math.Round
static const ssize_t S390X_BFP_ROUND_TOWARD_ZERO  = 5; // Math.Truncate
static const ssize_t S390X_BFP_ROUND_TOWARD_PINF  = 6; // Math.Ceiling
static const ssize_t S390X_BFP_ROUND_TOWARD_MINF  = 7; // Math.Floor

// wfmax/wfmin M6: Max/Min=1, MaxNumber/MinNumber=4.
static const ssize_t S390X_FP_MAXMIN        = 1;
static const ssize_t S390X_FP_MAXMIN_NUMBER = 4;


//---------------------------------------------------------------------
// genIntrinsic - generate code for a given intrinsic
//
// Arguments
//    treeNode - the GT_INTRINSIC node
//
// Return value:
//    None
//
void CodeGen::genIntrinsic(GenTreeIntrinsic* treeNode)
{
    GenTree* srcNode = treeNode->gtGetOp1();
    assert(srcNode != nullptr);

    genConsumeOperands(treeNode->AsOp());

    emitter*       emit           = GetEmitter();
    emitAttr       size           = emitActualTypeSize(treeNode);
    regNumber      dstReg         = treeNode->GetRegNum();
    regNumber      srcReg         = srcNode->GetRegNum();
    NamedIntrinsic intrinsicName  = treeNode->gtIntrinsicName;

    switch (intrinsicName)
    {
        case NI_System_Math_Abs:
        {
            assert(varTypeIsFloating(srcNode));
            assert(srcNode->TypeGet() == treeNode->TypeGet());
            emit->emitIns_R_R((size == EA_4BYTE) ? INS_lpebr : INS_lpdbr, size, dstReg, srcReg);
            break;
        }

        case NI_System_Math_Sqrt:
        {
            assert(varTypeIsFloating(srcNode));
            assert(srcNode->TypeGet() == treeNode->TypeGet());
            emit->emitIns_R_R((size == EA_4BYTE) ? INS_sqebr : INS_sqdbr, size, dstReg, srcReg);
            break;
        }

        case NI_System_Math_Ceiling:
        case NI_System_Math_Floor:
        case NI_System_Math_Truncate:
        case NI_System_Math_Round:
        {
            assert(treeNode->gtGetOp2() == nullptr);
            assert(varTypeIsFloating(srcNode));
            assert(srcNode->TypeGet() == treeNode->TypeGet());
            ssize_t mode = S390X_BFP_ROUND_TIES_TO_EVEN;
            if (intrinsicName == NI_System_Math_Ceiling)
            {
                mode = S390X_BFP_ROUND_TOWARD_PINF;
            }
            else if (intrinsicName == NI_System_Math_Floor)
            {
                mode = S390X_BFP_ROUND_TOWARD_MINF;
            }
            else if (intrinsicName == NI_System_Math_Truncate)
            {
                mode = S390X_BFP_ROUND_TOWARD_ZERO;
            }
            instruction ins = (size == EA_4BYTE) ? INS_fiebra : INS_fidbra;
            emit->emitIns_R_R_I(ins, size, dstReg, srcReg, mode);
            break;
        }

        case NI_System_Math_Max:
        case NI_System_Math_Min:
        case NI_System_Math_MaxNumber:
        case NI_System_Math_MinNumber:
        {
            GenTree* op2 = treeNode->gtGetOp2();
            assert(op2 != nullptr);
            assert(varTypeIsFloating(srcNode));
            assert(varTypeIsFloating(op2));
            bool isMax = (intrinsicName == NI_System_Math_Max) || (intrinsicName == NI_System_Math_MaxNumber);
            bool isNumber =
                (intrinsicName == NI_System_Math_MaxNumber) || (intrinsicName == NI_System_Math_MinNumber);
            instruction ins =
                (size == EA_4BYTE) ? (isMax ? INS_wfmaxsb : INS_wfminsb) : (isMax ? INS_wfmaxdb : INS_wfmindb);
            ssize_t mode = isNumber ? S390X_FP_MAXMIN_NUMBER : S390X_FP_MAXMIN;
            emit->emitIns_R_R_R_I(ins, size, dstReg, srcReg, op2->GetRegNum(), mode);
            break;
        }

        default:
            assert(!"genIntrinsic: Unsupported intrinsic");
            unreached();
    }

    genProduceReg(treeNode);
}

//---------------------------------------------------------------------
// genPutArgReg - generate code for a GT_PUTARG_REG node
//
// Arguments
//    tree - the GT_PUTARG_REG node
//
// Return value:
//    None
//
void CodeGen::genPutArgReg(GenTreeOp* tree)
{
    assert(tree->OperIs(GT_PUTARG_REG));

    var_types targetType = tree->TypeGet();
    regNumber targetReg  = tree->GetRegNum();

    assert(targetType != TYP_STRUCT);

    GenTree* op1 = tree->gtOp1;
    genConsumeReg(op1);

    // If child node is not already in the register we need, move it
    inst_Mov(targetType, targetReg, op1->GetRegNum(), /* canSkip */ true);

    genProduceReg(tree);
}

//---------------------------------------------------------------------
// genPutArgSplit - generate code for a GT_PUTARG_SPLIT node
//
// Arguments
//    tree - the GT_PUTARG_SPLIT node
//
// Return value:
//    None
//
void CodeGen::genPutArgSplit(GenTreePutArgSplit* treeNode)
{
    // GT_PUTARG_SPLIT is only created for s390x varargs structs that are split between the last
    // integer argument register and the stack (see S390xClassifier::Classify).
    JITDUMP("TODO-S390X: genPutArgSplit not implemented yet\n");
}

#ifdef FEATURE_SIMD
//----------------------------------------------------------------------------------
// genMultiRegStoreToSIMDLocal: store multi-reg value to a single-reg SIMD local
//
// Arguments:
//    lclNode  -  GentreeLclVar of GT_STORE_LCL_VAR
//
// Return Value:
//    None
//
void CodeGen::genMultiRegStoreToSIMDLocal(GenTreeLclVar* lclNode)
{

    _ASSERTE(!"NYI");
/*
    regNumber dst       = lclNode->GetRegNum();
    GenTree*  op1       = lclNode->gtGetOp1();
    GenTree*  actualOp1 = op1->gtSkipReloadOrCopy();
    unsigned  regCount  = actualOp1->GetMultiRegCount(compiler);
    assert(op1->IsMultiRegNode());
    genConsumeRegs(op1);

    // Treat dst register as a homogeneous vector with element size equal to the src size
    // Insert pieces in reverse order
    for (int i = regCount - 1; i >= 0; --i)
    {
        var_types type = op1->gtSkipReloadOrCopy()->GetRegTypeByIndex(i);
        regNumber reg  = actualOp1->GetRegByIndex(i);
        if (op1->IsCopyOrReload())
        {
            // GT_COPY/GT_RELOAD will have valid reg for those positions
            // that need to be copied or reloaded.
            regNumber reloadReg = op1->AsCopyOrReload()->GetRegNumByIdx(i);
            if (reloadReg != REG_NA)
            {
                reg = reloadReg;
            }
        }

        assert(reg != REG_NA);
        if (varTypeIsFloating(type))
        {
            // If the register piece was passed in a floating point register
            // Use a vector mov element instruction
            // src is not a vector, so it is in the first element reg[0]
            // mov dst[i], reg[0]
            // This effectively moves from `reg[0]` to `dst[i]`, leaving other dst bits unchanged till further
            // iterations
            // For the case where reg == dst, if we iterate so that we write dst[0] last, we eliminate the need for
            // a temporary
            GetEmitter()->emitIns_R_R_I_I(INS_mov, emitTypeSize(type), dst, reg, i, 0);
        }
        else
        {
            // If the register piece was passed in an integer register
            // Use a vector mov from general purpose register instruction
            // mov dst[i], reg
            // This effectively moves from `reg` to `dst[i]`
            GetEmitter()->emitIns_R_R_I(INS_mov, emitTypeSize(type), dst, reg, i);
        }
    }

    genProduceReg(lclNode);
*/
}
#endif // FEATURE_SIMD

//------------------------------------------------------------------------
// genRangeCheck: generate code for GT_BOUNDS_CHECK node.
//
void CodeGen::genRangeCheck(GenTree* oper)
{
    _ASSERTE(!"NYI");
    // TODO-S390X: compare index against array length (logical compare) and jump to the throw helper block
    // via genJumpToThrowHlpBlk. Needs ContainCheckBoundsChk (lowers390x.cpp) and the CC handling to be done first.
    JITDUMP("TODO-S390X: genRangeCheck not implemented yet\n");
}

//---------------------------------------------------------------------
// genCodeForPhysReg - generate code for a GT_PHYSREG node
//
// Arguments
//    tree - the GT_PHYSREG node
//
// Return value:
//    None
//
void CodeGen::genCodeForPhysReg(GenTreePhysReg* tree)
{
    _ASSERTE(!"NYI");
#if 0
    assert(tree->OperIs(GT_PHYSREG));

    var_types targetType = tree->TypeGet();
    regNumber targetReg  = tree->GetRegNum();

#ifdef TARGET_ARM64
    if (varTypeIsMask(targetType))
    {
        assert(tree->gtSrcReg == REG_FFR);
        GetEmitter()->emitIns_R(INS_sve_rdffr, EA_SCALABLE, targetReg);
    }
    else
#endif
    {
        inst_Mov(targetType, targetReg, tree->gtSrcReg, /* canSkip */ true);
        genTransferRegGCState(targetReg, tree->gtSrcReg);
    }

    genProduceReg(tree);
#endif
}

//---------------------------------------------------------------------
// genCodeForNullCheck - generate code for a GT_NULLCHECK node
//
// Arguments
//    tree - the GT_NULLCHECK node
//
// Return value:
//    None
//
void CodeGen::genCodeForNullCheck(GenTreeIndir* tree)
{
    assert(tree->OperIs(GT_NULLCHECK));
    genConsumeRegs(tree->gtOp1);
    regNumber addrReg = tree->gtOp1->GetRegNum();
    GetEmitter()->emitIns_R_R_I(ins_Load(tree->TypeGet()),
        emitActualTypeSize(tree), REG_R0, addrReg, 0);
}

//------------------------------------------------------------------------
// genCodeForShift: Generates the code sequence for a GenTree node that
// represents a bit shift or rotate operation (<<, >>, >>>, rol, ror).
//
// Arguments:
//    tree - the bit shift node (that specifies the type of bit shift to perform).
//
// Assumptions:
//    a) All GenTrees are register allocated.
//
void CodeGen::genCodeForShift(GenTree* tree)
{
    var_types   targetType = tree->TypeGet();
    instruction ins        = genGetInsForOper(tree);
    emitAttr    size       = emitActualTypeSize(tree);
    regNumber   dstReg     = tree->GetRegNum();

    assert(dstReg != REG_NA);

    genConsumeOperands(tree->AsOp());

    GenTree* operand = tree->gtGetOp1();
    GenTree* shiftBy = tree->gtGetOp2();
    if (!shiftBy->IsCnsIntOrI())
    {
        // Variable shift: R1=dstReg, R3=srcReg, B2=shiftReg, D2=0
        GetEmitter()->emitIns_R_R_S(ins, size, dstReg, operand->GetRegNum(), (int)shiftBy->GetRegNum(), 0);
    }
    else
    {
        unsigned immWidth   = emitter::getBitWidth(size); 
        unsigned shiftByImm = (unsigned)shiftBy->AsIntCon()->gtIconVal & (immWidth - 1);
        GetEmitter()->emitIns_R_R_S(ins, size, dstReg, operand->GetRegNum(), 0, shiftByImm);
    }

    genProduceReg(tree);
}

//------------------------------------------------------------------------
// genCodeForLclAddr: Generates the code for GT_LCL_ADDR.
//
// Arguments:
//    lclAddrNode - the node.
//
void CodeGen::genCodeForLclAddr(GenTreeLclFld* lclAddrNode)
{
    assert(lclAddrNode->OperIs(GT_LCL_ADDR));

    var_types targetType = lclAddrNode->TypeGet();
    emitAttr  size       = emitTypeSize(targetType);
    regNumber targetReg  = lclAddrNode->GetRegNum();

    noway_assert((targetType == TYP_BYREF) || (targetType == TYP_I_IMPL));

    unsigned lclNum = lclAddrNode->GetLclNum();
    unsigned offs   = lclAddrNode->GetLclOffs();

    // &smallLocal must address the low half of its stack home (sth/stc vs 4-byte load).
    LclVarDsc* varDsc = compiler->lvaGetDesc(lclNum);
    if (varTypeIsSmall(varDsc->TypeGet()) && !varDsc->lvIsStructField)
    {
        unsigned homeSize = genTypeSize(varDsc->GetStackSlotHomeType());
        unsigned typeSize = genTypeSize(varDsc->TypeGet());
        if (homeSize > typeSize)
        {
            offs += homeSize - typeSize;
        }
    }

    GetEmitter()->emitIns_R_S(INS_lay, size, targetReg, lclNum, offs);

    genProduceReg(lclAddrNode);
}

//------------------------------------------------------------------------
// genCodeForLclFld: Produce code for a GT_LCL_FLD node.
//
// Arguments:
//    tree - the GT_LCL_FLD node
//
void CodeGen::genCodeForLclFld(GenTreeLclFld* tree)
{
    assert(tree->OperIs(GT_LCL_FLD));

    var_types targetType = tree->TypeGet();
    regNumber targetReg  = tree->GetRegNum();
    emitter*  emit       = GetEmitter();

    NYI_IF(targetType == TYP_STRUCT, "GT_LCL_FLD: struct load local field not supported");
    assert(targetReg != REG_NA);

    unsigned offs   = tree->GetLclOffs();
    unsigned varNum = tree->GetLclNum();
    assert(varNum < compiler->lvaCount);

    {
        emitAttr    attr = emitActualTypeSize(targetType);
        instruction ins  = ins_Load(targetType);
        emit->emitIns_R_S(ins, attr, targetReg, varNum, offs);
    }

    genProduceReg(tree);
}

//------------------------------------------------------------------------
// genCodeForIndexAddr: Produce code for a GT_INDEX_ADDR node.
//
// Arguments:
//    tree - the GT_INDEX_ADDR node
//
void CodeGen::genCodeForIndexAddr(GenTreeIndexAddr* node)
{
    GenTree* const base  = node->Arr();
    GenTree* const index = node->Index();

    genConsumeReg(base);
    genConsumeReg(index);

    // NOTE: `genConsumeReg` marks the consumed register as not a GC pointer, as it assumes that the input registers
    // die at the first instruction generated by the node. This is not the case for `INDEX_ADDR`, however, as the
    // base register is multiply-used. As such, we need to mark the base register as containing a GC pointer until
    // we are finished generating the code for this node.

    //gcInfo.gcMarkRegPtrVal(base->GetRegNum(), base->TypeGet());
    assert(!varTypeIsGC(index->TypeGet()));

    // The index is never contained, even if it is a constant.
    assert(index->isUsedFromReg());

    const regNumber tmpReg = internalRegisters.Extract(node);
    regNumber indexReg = index->GetRegNum();

    DWORD scale;
    BitScanForward(&scale, node->gtElemSize);
    // Generate the bounds check if necessary.
    if (node->IsBoundsChecked())
    {
        GetEmitter()->emitIns_R_R_I(INS_l, EA_4BYTE, tmpReg, base->GetRegNum(), node->gtLenOffset);
        if (index->TypeIs(TYP_I_IMPL))
        {
            GetEmitter()->emitIns_R_R(INS_clgr, EA_8BYTE, indexReg, tmpReg);
        }
        else
        {
            GetEmitter()->emitIns_R_R(INS_clr, EA_4BYTE, indexReg, tmpReg);
        }
        //genJumpToThrowHlpBlk(EJ_hs, SCK_RNGCHK_FAIL, node->gtIndRngFailBB);
    }

    if (!index->TypeIs(TYP_I_IMPL))
    {
       GetEmitter()->emitIns_R_R(INS_lgfr, EA_8BYTE, tmpReg, indexReg);
       indexReg = tmpReg;
    }
    if (scale == 0)
    {
        GetEmitter()->emitIns_R_R_R(INS_agrk, EA_PTRSIZE, node->GetRegNum(), base->GetRegNum(), indexReg);
    }
    else
    {
        GetEmitter()->emitIns_R_R_R_I(INS_sllg, EA_PTRSIZE, tmpReg, indexReg, REG_R0, (int)scale);
        GetEmitter()->emitIns_R_R_R(INS_agrk, EA_PTRSIZE, node->GetRegNum(), base->GetRegNum(), tmpReg);
    }

    if (node->gtElemOffset != 0)
    {
        GetEmitter()->emitIns_R_R_I(INS_lay, EA_PTRSIZE, node->GetRegNum(), node->GetRegNum(), (ssize_t)node->gtElemOffset);
    }

    //gcInfo.gcMarkRegSetNpt(base->gtGetRegMask());

    genProduceReg(node);
}


//------------------------------------------------------------------------
// genCodeForIndir: Produce code for a GT_IND node.
//
// Arguments:
//    tree - the GT_IND node
//
void CodeGen::genCodeForIndir(GenTreeIndir* tree)
{
    assert(tree->OperIs(GT_IND));
    
    var_types   type      = tree->TypeGet();
    instruction ins       = ins_Load(type);
    regNumber   targetReg = tree->GetRegNum();
    
    genConsumeAddress(tree->Addr());
    
    GetEmitter()->emitInsLoadStoreOp(ins, emitActualTypeSize(type), targetReg, tree);
    genProduceReg(tree);
}

void CodeGen::genCodeForStoreInd(GenTreeStoreInd* tree)
{
    GenTree* data = tree->Data();
    GenTree* addr = tree->Addr();

    genConsumeAddress(addr);

    if (!data->isContained())
    {
        genConsumeRegs(data);
    }

    regNumber dataReg = data->GetRegNum();
    regNumber addrReg = addr->GetRegNum();

    var_types   type = tree->TypeGet();
    instruction ins  = ins_Store(type);

    GetEmitter()->emitInsLoadStoreOp(ins, emitActualTypeSize(type), dataReg, tree);
}

//#ifdef TARGET_ARM64

// The following classes
//   - InitBlockUnrollHelper
//   - CopyBlockUnrollHelper
// encapsulate algorithms that produce instruction sequences for inlined equivalents of memset() and memcpy() functions.
//
// Each class has a private template function that accepts an "InstructionStream" as a template class argument:
//   - InitBlockUnrollHelper::UnrollInitBlock<InstructionStream>(startDstOffset, byteCount, initValue)
//   - CopyBlockUnrollHelper::UnrollCopyBlock<InstructionStream>(startSrcOffset, startDstOffset, byteCount)
//
// The design goal is to separate optimization approaches implemented by the algorithms
// from the target platform specific details.
//
// InstructionStream is a "stream" of load/store instructions (i.e. ldr/ldp/str/stp) that represents an instruction
// sequence that will initialize a memory region with some value or copy values from one memory region to another.
//
// As far as UnrollInitBlock and UnrollCopyBlock concerned, InstructionStream implements the following class member
// functions:
//   - LoadPairRegs(offset, regSizeBytes)
//   - StorePairRegs(offset, regSizeBytes)
//   - LoadReg(offset, regSizeBytes)
//   - StoreReg(offset, regSizeBytes)
//
// There are three implementations of InstructionStream:
//   - CountingStream that counts how many instructions were pushed out of the stream
//   - VerifyingStream that validates that all the instructions in the stream are encodable on Arm64
//   - ProducingStream that maps the function to corresponding emitter functions
//
// The idea behind the design is that decision regarding what instruction sequence to emit
// (scalar instructions vs. SIMD instructions) is made by execution an algorithm producing an instruction sequence
// while counting the number of produced instructions and verifying that all the instructions are encodable.
//
// For example, using SIMD instructions might produce a shorter sequence but require "spilling" a value of a starting
// address
// to an integer register (due to stricter offset alignment rules for 16-byte wide SIMD instructions).
// This the CodeGen can take this fact into account before emitting an instruction sequence.
//
// Alternative design might have had VerifyingStream and ProducingStream fused into one class
// that would allow to undo an instruction if the sequence is not fully encodable.

//----------------------------------------------------------------------------------
// genCodeForInitBlkUnroll: Generate unrolled block initialization code.
//
// Arguments:
//    node - the GT_STORE_BLK node to generate code for
//
void CodeGen::genCodeForInitBlkUnroll(GenTreeBlk* node)
{

    assert(node->OperIs(GT_STORE_BLK));
    unsigned  dstLclNum      = BAD_VAR_NUM;
    regNumber dstAddrBaseReg = REG_NA;
    int       dstOffset      = 0;
    GenTree*  dstAddr        = node->Addr();
    if (!dstAddr->isContained())
    {
        dstAddrBaseReg = genConsumeReg(dstAddr);
    }
    else if (dstAddr->OperIsAddrMode())
    {
        assert(!dstAddr->AsAddrMode()->HasIndex());
        dstAddrBaseReg = genConsumeReg(dstAddr->AsAddrMode()->Base());
        dstOffset      = dstAddr->AsAddrMode()->Offset();
    }
    else
    {
        assert(dstAddr->OperIs(GT_LCL_ADDR));
        dstLclNum = dstAddr->AsLclVarCommon()->GetLclNum();
        dstOffset = dstAddr->AsLclVarCommon()->GetLclOffs();
    }
    GenTree* src = node->Data();
    if (src->OperIs(GT_INIT_VAL))
    {
        assert(src->isContained());
        src = src->gtGetOp1();
    }
    if (node->IsVolatile())
    {
        instGen_MemoryBarrier();
    }
    emitter* emit = GetEmitter();
    unsigned size = node->GetLayout()->GetSize();
    assert(size <= INT32_MAX);
    assert(dstOffset < INT32_MAX - static_cast<int>(size));
    regNumber srcReg = genConsumeReg(src);
    for (unsigned regSize = REGSIZE_BYTES; size > 0; size -= regSize, dstOffset += regSize)
    {
        while (regSize > size)
        {
            regSize /= 2;
        }
        instruction storeIns;
        emitAttr    attr;
        switch (regSize)
        {
            case 1:
                storeIns = INS_stc;
                attr     = EA_1BYTE;
                break;
            case 2:
                storeIns = INS_sth;
                attr     = EA_2BYTE;
                break;
            case 4:
                storeIns = INS_st;
                attr     = EA_4BYTE;
                break;
            case 8:
                storeIns = INS_stg;
                attr     = EA_8BYTE;
                break;
            default:
                unreached();
        }
        if (dstLclNum != BAD_VAR_NUM)
        {
            emit->emitIns_S_R(storeIns, attr, srcReg, dstLclNum, dstOffset);
        }
        else
        {
            emit->emitIns_R_R_I(storeIns, attr, srcReg, dstAddrBaseReg, dstOffset);
        }
    }
}

//----------------------------------------------------------------------------------
// genCodeForCpBlkUnroll: Generate unrolled block copy code.
//
// Arguments:
//    node - the GT_STORE_BLK node to generate code for
//
void CodeGen::genCodeForCpBlkUnroll(GenTreeBlk* node)
{
    assert(node->OperIs(GT_STORE_BLK));
    unsigned  dstLclNum      = BAD_VAR_NUM;
    regNumber dstAddrBaseReg = REG_NA;
    int       dstOffset      = 0;
    GenTree*  dstAddr        = node->Addr();
    if (!dstAddr->isContained())
    {
        dstAddrBaseReg = genConsumeReg(dstAddr);
    }
    else if (dstAddr->OperIsAddrMode())
    {
        assert(!dstAddr->AsAddrMode()->HasIndex());
        dstAddrBaseReg = genConsumeReg(dstAddr->AsAddrMode()->Base());
        dstOffset      = dstAddr->AsAddrMode()->Offset();
    }
    else
    {
        assert(dstAddr->OperIs(GT_LCL_ADDR));
        dstLclNum = dstAddr->AsLclVarCommon()->GetLclNum();
        dstOffset = dstAddr->AsLclVarCommon()->GetLclOffs();
    }
    unsigned  srcLclNum      = BAD_VAR_NUM;
    regNumber srcAddrBaseReg = REG_NA;
    int       srcOffset      = 0;
    GenTree*  src            = node->Data();
    assert(src->isContained());
    if (src->OperIs(GT_LCL_VAR, GT_LCL_FLD))
    {
        srcLclNum = src->AsLclVarCommon()->GetLclNum();
        srcOffset = src->AsLclVarCommon()->GetLclOffs();
    }
    else
    {
        assert(src->OperIs(GT_IND));
        GenTree* srcAddr = src->AsIndir()->Addr();
        if (!srcAddr->isContained())
        {
            srcAddrBaseReg = genConsumeReg(srcAddr);
        }
        else if (srcAddr->OperIsAddrMode())
        {
            srcAddrBaseReg = genConsumeReg(srcAddr->AsAddrMode()->Base());
            srcOffset      = srcAddr->AsAddrMode()->Offset();
        }
        else
        {
            assert(srcAddr->OperIs(GT_LCL_ADDR));
            srcLclNum = srcAddr->AsLclVarCommon()->GetLclNum();
            srcOffset = srcAddr->AsLclVarCommon()->GetLclOffs();
        }
    }
    if (node->IsVolatile())
    {
        instGen_MemoryBarrier();
    }
    emitter* emit = GetEmitter();
    unsigned size = node->GetLayout()->GetSize();
    assert(size <= INT32_MAX);
    assert(srcOffset < INT32_MAX - static_cast<int>(size));
    assert(dstOffset < INT32_MAX - static_cast<int>(size));
    regNumber tempReg = internalRegisters.Extract(node, RBM_ALLINT);
    for (unsigned regSize = REGSIZE_BYTES; size > 0; size -= regSize, srcOffset += regSize, dstOffset += regSize)
    {
        while (regSize > size)
        {
            regSize /= 2;
        }
        instruction loadIns;
        instruction storeIns;
        emitAttr    attr;
        switch (regSize)
        {
            case 1:
                loadIns  = INS_llgc;
                storeIns = INS_stc;
                attr     = EA_1BYTE;
                break;
            case 2:
                loadIns  = INS_llgh;
                storeIns = INS_sth;
                attr     = EA_2BYTE;
                break;
            case 4:
                loadIns  = INS_l;
                storeIns = INS_st;
                attr     = EA_4BYTE;
                break;
            case 8:
                loadIns  = INS_lg;
                storeIns = INS_stg;
                attr     = EA_8BYTE;
                break;
            default:
                unreached();
        }
        if (srcLclNum != BAD_VAR_NUM)
        {
            emit->emitIns_R_S(loadIns, attr, tempReg, srcLclNum, srcOffset);
        }
        else
        {
            emit->emitIns_R_R_I(loadIns, attr, tempReg, srcAddrBaseReg, srcOffset);
        }
        if (dstLclNum != BAD_VAR_NUM)
        {
            emit->emitIns_S_R(storeIns, attr, tempReg, dstLclNum, dstOffset);
        }
        else
        {
            emit->emitIns_R_R_I(storeIns, attr, tempReg, dstAddrBaseReg, dstOffset);
        }
    }
    if (node->IsVolatile())
    {
        instGen_MemoryBarrier(BARRIER_LOAD_ONLY);
    }
}

//------------------------------------------------------------------------
// genCodeForMemmove: Perform an unrolled memmove. The idea that we can
//    ignore the fact that src and dst might overlap if we save the whole
//    src to temp regs in advance, e.g. for memmove(dst: x1, src: x0, len: 30):
//
//       ldr   q16, [x0]
//       ldr   q17, [x0, #0x0E]
//       str   q16, [x1]
//       str   q17, [x1, #0x0E]
//
// Arguments:
//    tree - GenTreeBlk node
//
void CodeGen::genCodeForMemmove(GenTreeBlk* tree)
{
    _ASSERTE(!"NYI");
#if 0
#ifdef TARGET_ARM64
    // TODO-CQ: Support addressing modes, for now we don't use them
    GenTreeIndir* srcIndir = tree->Data()->AsIndir();
    assert(srcIndir->isContained() && !srcIndir->Addr()->isContained());

    regNumber dst  = genConsumeReg(tree->Addr());
    regNumber src  = genConsumeReg(srcIndir->Addr());
    unsigned  size = tree->Size();

    auto emitLoadStore = [&](bool load, unsigned regSize, regNumber tempReg, unsigned offset) {
        var_types memType;
        switch (regSize)
        {
            case 1:
                memType = TYP_UBYTE;
                break;
            case 2:
                memType = TYP_USHORT;
                break;
            case 4:
                memType = TYP_INT;
                break;
            case 8:
                memType = TYP_LONG;
                break;
            case 16:
                memType = TYP_SIMD16;
                break;
            default:
                unreached();
        }
        if (load)
        {
            GetEmitter()->emitIns_R_R_I(ins_Load(memType), emitTypeSize(memType), tempReg, src, offset);
        }
        else
        {
            GetEmitter()->emitIns_R_R_I(ins_Store(memType), emitTypeSize(memType), tempReg, dst, offset);
        }
    };

    // Eventually, we'll emit CPYP+CPYM+CPYE on armv9 for large sizes here.

    // Let's not use stp/ldp here and rely on the underlying peephole optimizations to merge subsequent
    // ldr/str pairs into stp/ldp, see https://github.com/dotnet/runtime/issues/64815
    unsigned simdSize = FP_REGSIZE_BYTES;
    if (size >= simdSize)
    {
        // Number of SIMD regs needed to save the whole src to regs.
        const unsigned numberOfSimdRegs = internalRegisters.Count(tree, RBM_ALLFLOAT);

        // Pop all temp regs to a local array, currently, this impl is limited with LSRA's MaxInternalCount
        regNumber tempRegs[LinearScan::MaxInternalCount] = {};
        for (unsigned i = 0; i < numberOfSimdRegs; i++)
        {
            tempRegs[i] = internalRegisters.Extract(tree, RBM_ALLFLOAT);
        }

        auto emitSimdLoadStore = [&](bool load) {
            unsigned offset   = 0;
            int      regIndex = 0;
            do
            {
                emitLoadStore(load, simdSize, tempRegs[regIndex++], offset);
                offset += simdSize;
                if (size == offset)
                {
                    break;
                }
                if ((size - offset) < simdSize)
                {
                    // Overlap with the previously processed data. We'll always use SIMD for simplicity
                    // TODO-CQ: Consider using smaller SIMD reg or GPR for the remainder.
                    offset = size - simdSize;
                }
            } while (true);
        };

        // load everything from SRC to temp regs
        emitSimdLoadStore(/* load */ true);
        // store them to DST
        emitSimdLoadStore(/* load */ false);
    }
    else
    {
        // Here we work with size 1..15
        assert((size > 0) && (size < FP_REGSIZE_BYTES));

        // Use overlapping loads/stores, e. g. for size == 9: "ldr x2, [x0]; ldr x3, [x0, #0x01]".
        const unsigned loadStoreSize = 1 << BitOperations::Log2(size);
        if (loadStoreSize == size)
        {
            const regNumber tmpReg = internalRegisters.GetSingle(tree, RBM_ALLINT);
            emitLoadStore(/* load */ true, loadStoreSize, tmpReg, 0);
            emitLoadStore(/* load */ false, loadStoreSize, tmpReg, 0);
        }
        else
        {
            assert(internalRegisters.Count(tree) == 2);
            const regNumber tmpReg1 = internalRegisters.Extract(tree, RBM_ALLINT);
            const regNumber tmpReg2 = internalRegisters.Extract(tree, RBM_ALLINT);
            emitLoadStore(/* load */ true, loadStoreSize, tmpReg1, 0);
            emitLoadStore(/* load */ true, loadStoreSize, tmpReg2, size - loadStoreSize);
            emitLoadStore(/* load */ false, loadStoreSize, tmpReg1, 0);
            emitLoadStore(/* load */ false, loadStoreSize, tmpReg2, size - loadStoreSize);
        }
    }
#else // TARGET_ARM64
    unreached();
#endif
#endif 
}

//------------------------------------------------------------------------
// genCodeForInitBlkLoop - Generate code for an InitBlk using an inlined for-loop.
//    It's needed for cases when size is too big to unroll and we're not allowed
//    to use memset call due to atomicity requirements.
//
// Arguments:
//    initBlkNode - the GT_STORE_BLK node
//
void CodeGen::genCodeForInitBlkLoop(GenTreeBlk* initBlkNode)
{
    GenTree* const dstNode = initBlkNode->Addr();
    genConsumeReg(dstNode);
    const regNumber dstReg = dstNode->GetRegNum();

    GenTree* const zeroNode = initBlkNode->Data();
    genConsumeReg(zeroNode);

    if (initBlkNode->IsVolatile())
    {
        // Issue full memory barrier before volatile initBlock
        instGen_MemoryBarrier();
    }

    const unsigned size = initBlkNode->GetLayout()->GetSize();
    assert(size > 0);

    emitter* emit = GetEmitter();

    // -------------------------------------------------------------
    // Case 1: Small/Medium block (<= 256 bytes)
    // A single XC instruction zeros up to 256 bytes with zero loops.
    // -------------------------------------------------------------
    if (size <= 256)
    {
        emit->emitIns_SS(INS_xc, size, dstReg, 0, dstReg, 0);
        return;
    }

    // -------------------------------------------------------------
    // Case 2: Large block (> 256 bytes)
    // Zero 256 bytes per iteration using XC in a loop.
    // -------------------------------------------------------------
    gcInfo.gcMarkRegPtrVal(dstReg, dstNode->TypeGet());

    const regNumber tempReg = internalRegisters.GetSingle(initBlkNode);

    // Calculate how many full 256-byte chunks and remaining bytes
    unsigned numChunks = size / 256;
    unsigned remainder = size % 256;

    // tempReg = dstReg + (numChunks * 256) [end pointer for 256-byte chunks]
    instGen_Set_Reg_To_Imm(EA_PTRSIZE, tempReg, numChunks * 256);
    emit->emitIns_R_R_R(INS_agrk, EA_PTRSIZE, tempReg, dstReg, tempReg);

    // We use a moving pointer in dstReg or an internal work register.
    // Let's use internal work register to preserve dstReg if needed, or advance tempReg:
    BasicBlock* loop = genCreateTempLabel();
    genDefineTempLabel(loop);

    // Zero 256 bytes
    emit->emitIns_SS(INS_xc, 256, dstReg, 0, dstReg, 0);

    // Advance dstReg by 256 bytes (LA dstReg, 256(dstReg))
    emit->emitIns_R_R_I(INS_lay, EA_PTRSIZE, dstReg, dstReg, 256);

    // Check if we reached end of 256-byte chunks
    emit->emitIns_R_R(INS_cgr, EA_PTRSIZE, dstReg, tempReg);
    inst_JMP(EJ_ne, loop);

    // Zero any trailing remainder (< 256 bytes)
    if (remainder > 0)
    {
        emit->emitIns_SS(INS_xc, remainder, dstReg, 0, dstReg, 0);
    }

    gcInfo.gcMarkRegSetNpt(genRegMask(dstReg));
}


/*****************************************************************************
 * This is the main entry point for all call code generation
 *
 * Call sequence on s390x:
 * 1. Evaluate and setup arguments (registers and stack)
 * 2. Align stack
 * 3. Emit the call instruction (BRASL/BASR)
 * 4. Cleanup stack if needed
 * 5. Handle return value
 * 6. Update GC tracking
 */

void CodeGen::genCall(GenTreeCall* call)
{
    // Get call type
    gtCallTypes callType = (gtCallTypes)call->gtCallType;

    JITDUMP("Generating call for %s\n",
            callType == CT_USER_FUNC ? "user function" :
            callType == CT_HELPER ? "helper" :
            callType == CT_INDIRECT ? "indirect" : "unknown");

    void*     callAddr = nullptr;
    regNumber callReg  = REG_NA;
    void*     indirection = nullptr;
    switch (callType)
    {
        case CT_USER_FUNC:
        {
            if (call->gtControlExpr == nullptr)
            {
                callAddr = call->gtDirectCallAddress;
            }
            break;
        }

        case CT_HELPER:
        {
            CorInfoHelpFunc helpFunc = compiler->eeGetHelperNum(call->gtCallMethHnd);

            callAddr = compiler->compGetHelperFtn(helpFunc, (void**)&indirection);
            break;
        }
        case CT_INDIRECT:
        {
            assert(call->gtCallAddr != nullptr);
            break;
        }

        default:
            unreached();
    }

    regMaskTP argRegsUsed = RBM_NONE;

    // Process each argument in the call
    for (CallArg& arg : call->gtArgs.LateArgs())
    {
        GenTree* argNode = arg.GetNode();

        // Check if argument is passed in register or on stack
        if (arg.AbiInfo.GetRegNum() != REG_STK)
        {
            regNumber argReg = arg.AbiInfo.GetRegNum();

            genConsumeReg(argNode);
            regNumber sourceReg = argNode->GetRegNum();

            inst_Mov(genActualType(argNode), argReg, sourceReg, /* canSkip */ true);

            argRegsUsed |= genRegMask(argReg);
        }
        else
        {
            // Argument passed on stack
            if (argNode->OperIs(GT_PUTARG_STK))
            {
                // GT_PUTARG_STK is a wrapper node already handled by lowering.
                // Skip to avoid double-processing and emitTypeSize(TYP_VOID) crash.
                continue;
            }
            unsigned stackOffset = arg.AbiInfo.ByteOffset;
            genPutArgStk(argNode, stackOffset);
        }
    }
    // TODO: storing the indirection cell address from (currently) R10 to stack(hardcoded to 8th slot as per the vm stubs).
    //Hardcoding R10 can be replaced with a temp register allocated by lsra at a later point in time.
    if (call->IsVirtualStub())
    {
        GetEmitter()->emitIns_R_R_I(INS_stg, EA_PTRSIZE, compiler->virtualStubParamInfo->GetReg(), REG_SPBASE, 8);
    }

    regMaskTP gcrefRegs = gcInfo.gcRegGCrefSetCur;
    regMaskTP byrefRegs = gcInfo.gcRegByrefSetCur;

    // Determine which registers will be killed by the call
    regMaskTP killMask = RBM_NONE;

    if (callType == CT_HELPER)
    {
        CorInfoHelpFunc helpFunc = compiler->eeGetHelperNum(call->gtCallMethHnd);
        killMask = compiler->compHelperCallKillSet(helpFunc);
    }
    else
    {
        // User function calls kill all caller-saved registers
        // caller-saved: r0-r5, r14, f0-f7
        killMask = RBM_CALLEE_TRASH | RBM_R14;
    }

    if (callType == CT_INDIRECT)
    {
        // Indirect call: BASR r14, callReg
        // This branches to address in callReg and saves return address in r14
        if (call->gtCallAddr != nullptr)
        {
            genConsumeReg(call->gtCallAddr);
            callReg = call->gtCallAddr->GetRegNum();
        }
        GetEmitter()->emitIns_R_R(INS_basr, EA_PTRSIZE, REG_R14, callReg);

        // Record call site for GC
        genDefineTempLabel(genCreateTempLabel());
    }
    else
    {
        unsigned argSize = compiler->lvaOutgoingArgSpaceSize;

        // Get return type size
        emitAttr retSize = EA_UNKNOWN;

        if (call->TypeGet() != TYP_VOID)
        {
            retSize = emitTypeSize(call->TypeGet());
        }
        emitter::EmitCallType emitType;
        regNumber indirReg = REG_NA;

        if (callAddr == nullptr)
        {
           if (call->gtControlExpr != nullptr)
           {
                genConsumeReg(call->gtControlExpr);
                indirReg = call->gtControlExpr->GetRegNum();
           }
           else
           {
                indirReg = REG_R1;
                instGen_Set_Reg_To_Imm(EA_PTR_DSP_RELOC, indirReg, (ssize_t)indirection);
                GetEmitter()->emitIns_R_R_I(INS_lg, EA_PTRSIZE, indirReg, indirReg, 0);
            }
            emitType = emitter::EC_INDIR_R;
        }
        else
        {
            emitType = emitter::EC_FUNC_TOKEN;
        }
        // Emit the call with full GC tracking
        GetEmitter()->emitIns_Call(
            emitType,
            call->gtCallMethHnd,
            INDEBUG_LDISASM_COMMA(nullptr)
            callAddr,
            argSize,
            retSize        MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(EA_UNKNOWN),
            gcInfo.gcVarPtrSetCur,
            gcrefRegs,
            byrefRegs,
            DebugInfo(),
            indirReg,     // ireg (for indirect)
            REG_NA,     // xreg (for scaled index)
            0,          // xmul (multiplier)
            0,          // disp (displacement)
            false       // isJump
        );
    }
    genDefinePendingCallLabel(call);
    // Mark killed registers as no longer containing GC pointers
    gcInfo.gcMarkRegSetNpt(killMask & ~argRegsUsed);

    var_types returnType = call->TypeGet();

    if (returnType != TYP_VOID)
    {
        regNumber returnReg;

        if (varTypeIsFloating(returnType))
        {
            returnReg = REG_V0;
        }
        else
        {
            returnReg = REG_R2;
        }

        // Get destination register for call result
        regNumber targetReg = call->GetRegNum();

        if (targetReg != REG_NA)
        {
            // move to target register if different
            inst_Mov(returnType, targetReg, returnReg, /* canSkip */ true);

            // Update GC tracking for return value
            if (varTypeIsGC(returnType))
            {
                gcInfo.gcMarkRegPtrVal(targetReg, returnType);
            }

            // Mark return register as containing the result
            genProduceReg(call);
        }
        else
        {
            // Return value is unused - no action needed
            // The value in r2/f0 will be overwritten by next operation
        }

        // Handle multi-register return values
        if (call->HasMultiRegRetVal())
        {
            // Second return value in r3
            regNumber secondRetReg = REG_R3;
            regNumber secondTargetReg = call->GetRegNum();

            if (secondTargetReg != REG_NA && secondTargetReg != secondRetReg)
            {
                GetEmitter()->emitIns_R_R(INS_lgr, EA_8BYTE,
                                         secondTargetReg, secondRetReg);
            }
        }
    }


    // If this was a tail call, we're done (no cleanup needed)
    if (call->IsTailCall())
    {
        // Tail call - control doesn't return here
        return;
    }

    // Update live GC variables after call
    genUpdateLife(call);

    JITDUMP("Call generation complete\n");
}

/*****************************************************************************
 * genPutArgStk: Generate code for GT_PUTARG_STK node
 */
void CodeGen::genPutArgStk(GenTreePutArgStk* treeNode)
{
    assert(treeNode->OperIs(GT_PUTARG_STK));
    GenTree*  src    = treeNode->Data();
    unsigned  offset = treeNode->getArgOffset();
    genPutArgStk(src, offset);
}

/*****************************************************************************
 * Helper: Put a single argument on the stack
 */

void CodeGen::genPutArgStk(GenTree* arg, unsigned offset)
{
    offset += S390X_REG_SAVE_AREA_SIZE; 

    var_types type = arg->TypeGet();
    emitAttr  size = emitTypeSize(type);

    if (arg->isContained())
    {
        // Handle contained constants or addresses
        if (arg->OperIs(GT_CNS_INT))
        {
            ssize_t value = arg->AsIntCon()->IconValue();

            // Load constant into temp register and store
            regNumber tempReg = REG_R0;

            if (value >= -32768 && value <= 32767)
            {
                GetEmitter()->emitIns_R_I(INS_lghi, EA_8BYTE, tempReg, value);
            }
            else
            {
                GetEmitter()->emitIns_R_I(INS_lgfi, EA_8BYTE, tempReg, value);
            }
            GetEmitter()->emitIns_R_R_I(INS_stg, size, tempReg,
                                       REG_SPBASE, offset);
        }
        else
        {
            // Other contained operands
            genConsumeRegs(arg);
        }
    }
    else
    {
        // Argument is in a register - store to stack
        regNumber argReg = genConsumeReg(arg);

        instruction storeIns;

        if (varTypeIsFloating(type))
        {
            storeIns = (type == TYP_FLOAT) ? INS_stey : INS_stdy;
        }
        else
        {
            storeIns = INS_stg;
        }

        GetEmitter()->emitIns_R_R_I(storeIns, size, argReg,
                                   REG_SPBASE, offset);
    }
}

//------------------------------------------------------------------------
// genCallInstruction - Generate instructions necessary to transfer control to the call.
//
// Arguments:
//    call - the GT_CALL node
//
// Remaks:
//   For tailcalls this function will generate a jump.
//
void CodeGen::genCallInstruction(GenTreeCall* call)
{
    _ASSERTE(!"NYI");
    // TODO-S390X: emit the call/jump for fast tail calls (see genReturn). genCall emits ordinary calls inline.
    JITDUMP("TODO-S390X: genCallInstruction not implemented yet\n");
}

//------------------------------------------------------------------------
// genJmpPlaceVarArgs:
//   Generate code to place all varargs correctly for a JMP.
//
void CodeGen::genJmpPlaceVarArgs()
{
    // TODO-S390X: only needed if native varargs are ever supported; not reachable today because
    // compFeatureVarArg() is false for this Unix target.
    _ASSERTE(!"NYI");
    // Native varargs are only supported on Windows (see compFeatureVarArg()), so this is never reached on s390x.
}

//--------------------------------------------------------------------------
// genIntCastOverflowCheck: Generate overflow checking code for an integer cast.
//
// Arguments:
//    cast - The GT_CAST node
//    desc - The cast description
//    reg  - The register containing the value to check
//
void CodeGen::genIntCastOverflowCheck(GenTreeCast* cast, const GenIntCastDesc& desc, regNumber reg)
{
    switch (desc.CheckKind())
    {
        case GenIntCastDesc::CHECK_POSITIVE:
        {
            // Value must be >= 0.
            // ltgr sets CC from the register value (CC=1 if negative).
            // For 32-bit source, use cfi with 0 since ltgr is 64-bit only.
            if (desc.CheckSrcSize() == 8)
            {
                GetEmitter()->emitIns_R_R(INS_ltgr, EA_8BYTE, reg, reg);
            }
            else
            {
                GetEmitter()->emitIns_R_I(INS_cfi, EA_4BYTE, reg, 0);
            }
            genJumpToThrowHlpBlk(EJ_lt, SCK_OVERFLOW);
        }
        break;

#ifdef TARGET_64BIT
        case GenIntCastDesc::CHECK_UINT_RANGE:
        {
            // Value must fit in [0, 0xFFFFFFFF].
            // clgfr zero-extends the lower 32 bits and compares with the full
            // 64-bit value in a single instruction. If they differ, the value
            // has non-zero upper bits or is negative — both mean overflow.
            GetEmitter()->emitIns_R_R(INS_clgfr, EA_8BYTE, reg, reg);
            genJumpToThrowHlpBlk(EJ_ne, SCK_OVERFLOW);
        }
        break;

        case GenIntCastDesc::CHECK_POSITIVE_INT_RANGE:
        {
            // Value must fit in [0, 0x7FFFFFFF].
            // Shift right by 31 — if any of the upper 33 bits are set, overflow.
            GetEmitter()->emitIns_R_R_I(INS_srlg, EA_8BYTE, REG_R1, reg, 31);
            GetEmitter()->emitIns_R_R(INS_ltgr, EA_8BYTE, REG_R1, REG_R1);
            genJumpToThrowHlpBlk(EJ_ne, SCK_OVERFLOW);
        }
        break;

        case GenIntCastDesc::CHECK_INT_RANGE:
        {
            // Value must fit in [INT32_MIN, INT32_MAX].
            // cgfr sign-extends the lower 32 bits and compares with the full
            // 64-bit value in a single instruction. If they differ, the value
            // doesn't fit in a signed 32-bit int.
            GetEmitter()->emitIns_R_R(INS_cgfr, EA_8BYTE, reg, reg);
            genJumpToThrowHlpBlk(EJ_ne, SCK_OVERFLOW);
        }
        break;
#endif

        default:
        {
            assert(desc.CheckKind() == GenIntCastDesc::CHECK_SMALL_INT_RANGE);
            const int castMaxValue = desc.CheckSmallIntMax();
            const int castMinValue = desc.CheckSmallIntMin();

            instruction cmpIns = (desc.CheckSrcSize() == 8) ? INS_cgfi : INS_cfi;
            emitAttr    cmpSize = EA_ATTR(desc.CheckSrcSize());

            if (castMinValue == 0)
            {
                // Unsigned small type (byte, ushort): compare logical against max+1
                instruction clIns = (desc.CheckSrcSize() == 8) ? INS_clgfi : INS_clfi;
                GetEmitter()->emitIns_R_I(clIns, cmpSize, reg, castMaxValue + 1);
                genJumpToThrowHlpBlk(EJ_ge, SCK_OVERFLOW);
            }
            else
            {
                // Signed small type (sbyte, short): check val > max OR val < min
                GetEmitter()->emitIns_R_I(cmpIns, cmpSize, reg, castMaxValue);
                genJumpToThrowHlpBlk(EJ_gt, SCK_OVERFLOW);

                GetEmitter()->emitIns_R_I(cmpIns, cmpSize, reg, castMinValue);
                genJumpToThrowHlpBlk(EJ_lt, SCK_OVERFLOW);
            }
        }
        break;
    }
}

//------------------------------------------------------------------------
// genIntToIntCast: Generate code for an integer cast, with or without overflow check.
//
// Arguments:
//    cast - The GT_CAST node
//
// Assumptions:
//    Neither the source nor target type can be a floating point type.
//
void CodeGen::genIntToIntCast(GenTreeCast* cast)
{
    genConsumeRegs(cast->CastOp());

    GenTree* const  src    = cast->CastOp();
    const regNumber srcReg = src->isUsedFromReg() ? src->GetRegNum() : REG_NA;
    const regNumber dstReg = cast->GetRegNum();
    emitter* const  emit   = GetEmitter();

    assert(genIsValidIntReg(dstReg));

    GenIntCastDesc desc(cast);

    if (desc.CheckKind() != GenIntCastDesc::CHECK_NONE)
    {
        assert(genIsValidIntReg(srcReg));
        genIntCastOverflowCheck(cast, desc, srcReg);
    }

    if ((desc.ExtendKind() != GenIntCastDesc::COPY) || (srcReg != dstReg))
    {
        instruction ins;
        emitAttr    attr;

        switch (desc.ExtendKind())
        {
            case GenIntCastDesc::ZERO_EXTEND_SMALL_INT:
                if (desc.ExtendSrcSize() == 1)
                {
                    ins  = INS_llgcr;
                    attr = EA_1BYTE;
                }
                else
                {
                    ins  = INS_llghr;
                    attr = EA_2BYTE;
                }
                break;
            case GenIntCastDesc::SIGN_EXTEND_SMALL_INT:
                if (desc.ExtendSrcSize() == 1)
                {
                    ins  = INS_lgbr;
                    attr = EA_1BYTE;
                }
                else
                {
                    ins  = INS_lghr;
                    attr = EA_2BYTE;
                }
                break;
#ifdef TARGET_64BIT
            case GenIntCastDesc::ZERO_EXTEND_INT:
                ins  = INS_llgfr;
                attr = EA_4BYTE;
                break;
            case GenIntCastDesc::SIGN_EXTEND_INT:
                ins  = INS_lgfr;
                attr = EA_4BYTE;
                break;
#endif // TARGET_64BIT
            case GenIntCastDesc::COPY:
                if (desc.ExtendSrcSize() == 4)
                {
                    ins  = INS_lr;
                    attr = EA_4BYTE;
                }
                else
                {
                    ins  = INS_lgr;
                    attr = EA_8BYTE;
                }
                break;
            case GenIntCastDesc::LOAD_ZERO_EXTEND_SMALL_INT:
                if (desc.ExtendSrcSize() == 1)
                {
                    ins  = INS_llgc;
                    attr = EA_1BYTE;
                }
                else
                {
                    ins  = INS_llgh;
                    attr = EA_2BYTE;
                }
                break;
            case GenIntCastDesc::LOAD_SIGN_EXTEND_SMALL_INT:
                if (desc.ExtendSrcSize() == 1)
                {
                    ins  = INS_lgb;
                    attr = EA_1BYTE;
                }
                else
                {
                    ins  = INS_lgh;
                    attr = EA_2BYTE;
                }
                break;
#ifdef TARGET_64BIT
            case GenIntCastDesc::LOAD_ZERO_EXTEND_INT:
                ins  = INS_llgf;
                attr = EA_4BYTE;
                break;
            case GenIntCastDesc::LOAD_SIGN_EXTEND_INT:
                ins  = INS_lgf;
                attr = EA_4BYTE;
                break;
#endif // TARGET_64BIT
            case GenIntCastDesc::LOAD_SOURCE:
                if (desc.ExtendSrcSize() == 4)
                {
                    ins  = INS_l;
                    attr = EA_4BYTE;
                }
                else
                {
                    ins  = INS_lg;
                    attr = EA_8BYTE;
                }
                break;
            default:
                unreached();
        }

        if (srcReg != REG_NA)
        {
            GetEmitter()->emitIns_R_R(ins, attr, dstReg, srcReg);
        }
        else
        {
            assert(src->isUsedFromMemory());

            if (src->isUsedFromSpillTemp())
            {
                assert(src->IsRegOptional());

                TempDsc* tmpDsc = getSpillTempDsc(src);
                unsigned tmpNum = tmpDsc->tdTempNum();
                regSet.tmpRlsTemp(tmpDsc);

                emit->emitIns_R_S(ins, attr, dstReg, tmpNum, 0);
            }
            else if (src->OperIsLocal())
            {
                emit->emitIns_R_S(ins, attr, dstReg, src->AsLclVarCommon()->GetLclNum(),
                                  src->AsLclVarCommon()->GetLclOffs());
            }
            else
            {
                assert(src->OperIs(GT_IND) && !src->AsIndir()->IsVolatile() && !src->AsIndir()->IsUnaligned());
                emit->emitIns_R_R_I(ins, attr, dstReg, src->AsIndir()->Base()->GetRegNum(),
                                    static_cast<int>(src->AsIndir()->Offset()));
            }
        }
    }

    genProduceReg(cast);
}

//------------------------------------------------------------------------
// genFloatToFloatCast: Generate code for a cast between float and double
//
// Arguments:
//    treeNode - The GT_CAST node
//
// Return Value:
//    None.
//
// Assumptions:
//    Cast is a non-overflow conversion.
//    The treeNode must have an assigned register.
//    The cast is between float and double.
//
void CodeGen::genFloatToFloatCast(GenTree* treeNode)
{
    // float <--> double conversions are always non-overflow ones
    assert(treeNode->OperGet() == GT_CAST);
    assert(!treeNode->gtOverflow());

    regNumber targetReg = treeNode->GetRegNum();
    GenTree* op1 = treeNode->AsOp()->gtOp1;
    assert(genIsValidFloatReg(targetReg));
    assert(genIsValidFloatReg(op1->GetRegNum())); // Must be a valid float reg.


    var_types dstType = treeNode->CastToType();
    var_types srcType = op1->TypeGet();
    assert(varTypeIsFloating(srcType) && varTypeIsFloating(dstType));

    genConsumeOperands(treeNode->AsOp());
    instruction ins;
    switch (srcType)
    {
        case TYP_FLOAT:
            if (dstType == TYP_DOUBLE)
                ins = INS_ldebr;
            else
                _ASSERTE(!"NYI");
            break;
        case TYP_DOUBLE:
            if (dstType == TYP_FLOAT)
                ins = INS_ledbr;
            else
                _ASSERTE(!"NYI");
            break;
        default:
            _ASSERTE("Unhandled type");
            unreached();
            break;
    }

    GetEmitter()->emitIns_R_R(ins, emitTypeSize(dstType), treeNode->GetRegNum(), op1->GetRegNum());


    genProduceReg(treeNode);
}

//------------------------------------------------------------------------
// genCreateAndStoreGCInfo: Create and record GC Info for the function.
//
void CodeGen::genCreateAndStoreGCInfo(unsigned            codeSize,
                                      unsigned            prologSize,
                                      unsigned epilogSize DEBUGARG(void* codePtr))
{
    // TODO-S390X: GC info is not generated yet. The commented-out code below is the generic GcInfoEncoder
    // flow that s390x will need.
    JITDUMP("TODO-S390X: genCreateAndStoreGCInfo not implemented yet\n");
/*
    IAllocator*    allowZeroAlloc = new (compiler, CMK_GC) CompIAllocator(compiler->getAllocatorGC());
    GcInfoEncoder* gcInfoEncoder  = new (compiler, CMK_GC)
        GcInfoEncoder(compiler->info.compCompHnd, compiler->info.compMethodInfo, allowZeroAlloc, NOMEM);
    assert(gcInfoEncoder != nullptr);

    // Follow the code pattern of the x86 gc info encoder (genCreateAndStoreGCInfoJIT32).
    gcInfo.gcInfoBlockHdrSave(gcInfoEncoder, codeSize, prologSize);

    // We keep the call count for the second call to gcMakeRegPtrTable() below.
    unsigned callCnt = 0;

    // First we figure out the encoder ID's for the stack slots and registers.
    gcInfo.gcMakeRegPtrTable(gcInfoEncoder, codeSize, prologSize, GCInfo::MAKE_REG_PTR_MODE_ASSIGN_SLOTS, &callCnt);

    // Now we've requested all the slots we'll need; "finalize" these (make more compact data structures for them).
    gcInfoEncoder->FinalizeSlotIds();

    // Now we can actually use those slot ID's to declare live ranges.
    gcInfo.gcMakeRegPtrTable(gcInfoEncoder, codeSize, prologSize, GCInfo::MAKE_REG_PTR_MODE_DO_WORK, &callCnt);

    if (compiler->opts.IsReversePInvoke())
    {
        unsigned reversePInvokeFrameVarNumber = compiler->lvaReversePInvokeFrameVar;
        assert(reversePInvokeFrameVarNumber != BAD_VAR_NUM);
        const LclVarDsc* reversePInvokeFrameVar = compiler->lvaGetDesc(reversePInvokeFrameVarNumber);
        gcInfoEncoder->SetReversePInvokeFrameSlot(reversePInvokeFrameVar->GetStackOffset());
    }

    gcInfoEncoder->Build();

    // GC Encoder automatically puts the GC info in the right spot using ICorJitInfo::allocGCInfo(size_t)
    // let's save the values anyway for debugging purposes
    compiler->compInfoBlkAddr = gcInfoEncoder->Emit();
    compiler->compInfoBlkSize = 0; // not exposed by the GCEncoder interface
				   */
}

// clang-format off
const CodeGen::GenConditionDesc CodeGen::GenConditionDesc::map[32]
{
    { },       // NONE
    { },       // 1
    { EJ_lt }, // SLT
    { EJ_le }, // SLE
    { EJ_ge }, // SGE
    { EJ_gt }, // SGT
    { },       // S
    { },       // NS

    { EJ_eq }, // EQ
    { EJ_ne }, // NE
    { EJ_lt }, // ULT
    { EJ_le }, // ULE
    { EJ_ge }, // UGE
    { EJ_gt }, // UGT
    { },       // C
    { },       // NC

    { EJ_eq }, // FEQ
    { EJ_ne }, // FNE
    { EJ_lt }, // FLT
    { EJ_le }, // FLE
    { EJ_ge }, // FGE
    { EJ_gt }, // FGT
    { },       // O
    { },       // NO

    { EJ_eq }, // FEQU
    { EJ_ne }, // FNEU
    { EJ_lt }, // FLTU
    { EJ_le }, // FLEU
    { EJ_ge }, // FGEU
    { EJ_gt }, // FGTU
    { },       // P
    { },       // NP
};
// clang-format on

//------------------------------------------------------------------------
// inst_SETCC: Generate code to set a register to 0 or 1 based on a condition.
//
// Arguments:
//   condition - The condition
//   type      - The type of the value to be produced
//   dstReg    - The destination register to be set to 1 or 0
//
void CodeGen::inst_SETCC(GenCondition condition, var_types type, regNumber dstReg)
{
    assert(varTypeIsIntegral(type));
    assert(genIsValidIntReg(dstReg));
    instruction branchIns;
    switch (condition.GetCode())
    {
        case GenCondition::EQ:  branchIns = INS_beq; break;
        case GenCondition::NE:  branchIns = INS_bne; break;
        case GenCondition::SLT: branchIns = INS_blt; break;
        case GenCondition::SLE: branchIns = INS_ble; break;
        case GenCondition::SGE: branchIns = INS_bge; break;
        case GenCondition::SGT: branchIns = INS_bgt; break;
        case GenCondition::ULT: branchIns = INS_blt; break;
        case GenCondition::ULE: branchIns = INS_ble; break;
        case GenCondition::UGE: branchIns = INS_bge; break;
        case GenCondition::UGT: branchIns = INS_bgt; break;
        case GenCondition::FEQ: branchIns = INS_beq; break;
        case GenCondition::FNE: branchIns = INS_bne; break;
        case GenCondition::FLT: branchIns = INS_blt; break;
        case GenCondition::FLE: branchIns = INS_ble; break;
        case GenCondition::FGE: branchIns = INS_bge; break;
        case GenCondition::FGT: branchIns = INS_bgt; break;
        default: unreached();
    }
    // Materialize 0/1:
    //   lgfi  dstReg, 1       ; assume true
    //   brcl  <cond>, skip    ; if condition met, skip the "load 0"
    //   lgfi  dstReg, 0       ; condition not met
    // skip:
    GetEmitter()->emitIns_R_I(INS_lgfi, EA_4BYTE, dstReg, 1, INS_OPTS_NONE,
                              INS_SCALABLE_OPTS_NONE DEBUGARG(0) DEBUGARG(GTF_EMPTY));
    GetEmitter()->emitIns_J(branchIns, nullptr, 1);
    GetEmitter()->emitIns_R_I(INS_lgfi, EA_4BYTE, dstReg, 0, INS_OPTS_NONE,
                              INS_SCALABLE_OPTS_NONE DEBUGARG(0) DEBUGARG(GTF_EMPTY));
}

//------------------------------------------------------------------------
// inst_JMP: Generate a jump instruction.
//
void CodeGen::inst_JMP(emitJumpKind jmp, BasicBlock* tgtBlock)
{
    GetEmitter()->emitIns_J(emitter::emitJumpKindToIns(jmp), tgtBlock);
}

//------------------------------------------------------------------------
// instGen_MemoryBarrier: Generate a memory barrier instruction.
//
void CodeGen::instGen_MemoryBarrier(BarrierKind barrierKind)
{
    //we don't support read or write barriers copying arm's implementation
    // s390x has strong memory ordering -- most barriers are no-ops.
    // A full barrier can use BCR 15,0 (serialization) if needed later.

    // TODO-S390X: s390x has strong memory ordering, so no barrier is emitted yet.
    //  - BARRIER_LOAD_ONLY needs nothing.
    //  - BARRIER_FULL may need a serialization instruction (BCR 14,0 / BCR 15,0)
    //    to order a store before a subsequent load.
}

// TODO-S390X: On main, CORINFO_HELP_ASSIGN_BYREF and genCodeForCpObj are gone
// (https://github.com/dotnet/runtime/pull/128542). Copies go through new
// lowering (ASSIGN_REF / CHECKED_ASSIGN_REF, bulk barriers). Drop this when
// we rebase onto main.
void CodeGen::genCodeForCpObj(GenTreeBlk* cpObjNode)
{
    GenTree*  dstAddr     = cpObjNode->Addr();
    GenTree*  source      = cpObjNode->Data();
    var_types srcAddrType = TYP_BYREF;
    assert(source->isContained());
    if (source->gtOper == GT_IND)
    {
        GenTree* srcAddr = source->gtGetOp1();
        assert(!srcAddr->isContained());
        srcAddrType = srcAddr->TypeGet();
    }
    else
    {
        noway_assert(source->IsLocal());
    }
    bool dstOnStack =
        dstAddr->gtSkipReloadOrCopy()->OperIs(GT_LCL_ADDR) || cpObjNode->GetLayout()->IsStackOnly(compiler);
#ifdef DEBUG
    assert(!dstAddr->isContained());
    assert(cpObjNode->GetLayout()->HasGCPtr());
#endif
    genConsumeBlockOp(cpObjNode, REG_WRITE_BARRIER_DST_BYREF, REG_WRITE_BARRIER_SRC_BYREF, REG_NA);
    gcInfo.gcMarkRegPtrVal(REG_WRITE_BARRIER_SRC_BYREF, srcAddrType);
    gcInfo.gcMarkRegPtrVal(REG_WRITE_BARRIER_DST_BYREF, dstAddr->TypeGet());
    ClassLayout* layout = cpObjNode->GetLayout();
    unsigned     slots  = layout->GetSlotCount();
    regNumber tmpReg = internalRegisters.Extract(cpObjNode, RBM_ALLINT);
    assert(genIsValidIntReg(tmpReg));
    assert(tmpReg != REG_WRITE_BARRIER_SRC_BYREF);
    assert(tmpReg != REG_WRITE_BARRIER_DST_BYREF);
    if (cpObjNode->IsVolatile())
    {
        instGen_MemoryBarrier();
    }
    emitter* emit = GetEmitter();
    if (dstOnStack)
    {
        for (unsigned i = 0; i < slots; i++)
        {
            emitAttr attr = emitTypeSize(layout->GetGCPtrType(i));
            emit->emitIns_R_R_I(INS_lg, attr, tmpReg, REG_WRITE_BARRIER_SRC_BYREF, 0);
            emit->emitIns_R_I(INS_aghi, EA_8BYTE, REG_WRITE_BARRIER_SRC_BYREF, TARGET_POINTER_SIZE);
            emit->emitIns_R_R_I(INS_stg, attr, tmpReg, REG_WRITE_BARRIER_DST_BYREF, 0);
            emit->emitIns_R_I(INS_aghi, EA_8BYTE, REG_WRITE_BARRIER_DST_BYREF, TARGET_POINTER_SIZE);
        }
    }
    else
    {
        unsigned gcPtrCount = layout->GetGCPtrCount();
        for (unsigned i = 0; i < slots; i++)
        {
            if (!layout->IsGCPtr(i))
            {
                emit->emitIns_R_R_I(INS_lg, EA_8BYTE, tmpReg, REG_WRITE_BARRIER_SRC_BYREF, 0);
                emit->emitIns_R_I(INS_aghi, EA_8BYTE, REG_WRITE_BARRIER_SRC_BYREF, TARGET_POINTER_SIZE);
                emit->emitIns_R_R_I(INS_stg, EA_8BYTE, tmpReg, REG_WRITE_BARRIER_DST_BYREF, 0);
                emit->emitIns_R_I(INS_aghi, EA_8BYTE, REG_WRITE_BARRIER_DST_BYREF, TARGET_POINTER_SIZE);
            }
            else
            {
                genEmitHelperCall(CORINFO_HELP_ASSIGN_BYREF, 0, EA_PTRSIZE);
                gcPtrCount--;
            }
        }
        assert(gcPtrCount == 0);
    }
    if (cpObjNode->IsVolatile())
    {
        instGen_MemoryBarrier(BARRIER_LOAD_ONLY);
    }
    gcInfo.gcMarkRegSetNpt(RBM_WRITE_BARRIER_SRC_BYREF | RBM_WRITE_BARRIER_DST_BYREF);
}

//------------------------------------------------------------------------
// genCodeForStoreBlk: Produce code for a GT_STORE_BLK node.
//
// Arguments:
//    tree - the node
//
void CodeGen::genCodeForStoreBlk(GenTreeBlk* blkOp)
{
    assert(blkOp->OperIs(GT_STORE_BLK));
    bool isCopyBlk = blkOp->OperIsCopyBlkOp();
    switch (blkOp->gtBlkOpKind)
    {
        case GenTreeBlk::BlkOpKindCpObjUnroll:
            assert(!blkOp->gtBlkOpGcUnsafe);
            genCodeForCpObj(blkOp->AsBlk());
            break;
        case GenTreeBlk::BlkOpKindLoop:
            assert(!isCopyBlk);
            genCodeForInitBlkLoop(blkOp);
            break;
        case GenTreeBlk::BlkOpKindUnroll:
        case GenTreeBlk::BlkOpKindUnrollMemmove:
            if (isCopyBlk)
            {
                if (blkOp->gtBlkOpGcUnsafe)
                {
                    GetEmitter()->emitDisableGC();
                }
                if (blkOp->gtBlkOpKind == GenTreeBlk::BlkOpKindUnroll)
                {
                    genCodeForCpBlkUnroll(blkOp);
                }
                else
                {
                    assert(blkOp->gtBlkOpKind == GenTreeBlk::BlkOpKindUnrollMemmove);
                    genCodeForMemmove(blkOp);
                }
                if (blkOp->gtBlkOpGcUnsafe)
                {
                    GetEmitter()->emitEnableGC();
                }
            }
            else
            {
                assert(!blkOp->gtBlkOpGcUnsafe);
                genCodeForInitBlkUnroll(blkOp);
            }
            break;
        default:
            unreached();
	}
}

//------------------------------------------------------------------------
// genScaledAdd: A helper for genLeaInstruction.
//
void CodeGen::genScaledAdd(emitAttr attr, regNumber targetReg, regNumber baseReg, regNumber indexReg, int scale)
{
    emitter* emit = GetEmitter();
    if (scale == 0)
    {
        // target = base + index
        emit->emitIns_R_R_R(INS_agrk, EA_PTRSIZE, targetReg, baseReg, indexReg);
    }
    else
    {
        // target = base + index << scale
        // s390x has no add-with-shift, so we shift first then add
        emit->emitIns_R_R_R_I(INS_sllg, EA_PTRSIZE, targetReg, indexReg, REG_R0, scale);
        emit->emitIns_R_R_R(INS_agrk, EA_PTRSIZE, targetReg, baseReg, targetReg);
    }
}


static instruction ins3RegTo2Reg(instruction ins)
{
    switch (ins)
    {
        case INS_agrk:   return INS_agr;
        case INS_ark:    return INS_ar;
        case INS_sgrk:   return INS_sgr;
        case INS_srk:    return INS_sr;
        case INS_ngrk:   return INS_ngr;
        case INS_nrk:    return INS_nr;
        case INS_ogrk:   return INS_ogr;
        case INS_ork:    return INS_or;
        case INS_xgrk:   return INS_xgr;
        case INS_xrk:    return INS_xr;
        case INS_msgrkc: return INS_msgr;
        case INS_mul:    return INS_msr;
        default:         return INS_invalid;
    }
}

//------------------------------------------------------------------------
// genCodeForBinary: Generate code for many binary arithmetic operators
// This method is expected to have called genConsumeOperands() before calling it.
//
// Arguments:
//    treeNode - The binary operation for which we are generating code.
//
// Return Value:
//    None.
//
// Notes:
//    Mul and div are not handled here.
//    See the assert below for the operators that are handled.

void CodeGen::genCodeForBinary(GenTreeOp* treeNode)
{
    regNumber        targetReg  = treeNode->GetRegNum();
    var_types        targetType = treeNode->TypeGet();
    emitter*         emit       = GetEmitter();

    assert(treeNode->OperIs(GT_ADD, GT_SUB, GT_MUL, GT_DIV, GT_OR, GT_XOR, GT_AND,
                            GT_AND_NOT));

    GenTree* op1 = treeNode->gtGetOp1();
    GenTree* op2 = treeNode->gtGetOp2();

    instruction ins = genGetInsForOper(treeNode);

    // The arithmetic node must be sitting in a register (since it's not contained)
    noway_assert(targetReg != REG_NA);

    if (varTypeIsFloating(targetType))
    {
        // 3-register vector form: result in v1, inputs in v2/v3.
        assert(!op1->isContained());
        assert(!op2->isContained());

        regNumber left  = op1->GetRegNum();
        regNumber right = op2->GetRegNum();
        emitAttr  size  = (targetType == TYP_FLOAT) ? EA_4BYTE : EA_8BYTE;

        instruction vins;
        if (targetType == TYP_FLOAT)
        {
            switch (treeNode->OperGet())
            {
                case GT_ADD: vins = INS_wfasb; break;
                case GT_SUB: vins = INS_wfssb; break;
                case GT_MUL: vins = INS_wfmsb; break;
                case GT_DIV: vins = INS_wfdsb; break;
                default: unreached();
            }
        }
        else
        {
            switch (treeNode->OperGet())
            {
                case GT_ADD: vins = INS_wfadb; break;
                case GT_SUB: vins = INS_wfsdb; break;
                case GT_MUL: vins = INS_wfmdb; break;
                case GT_DIV: vins = INS_wfddb; break;
                default: unreached();
            }
        }

        emit->emitIns_R_R_R(vins, size, targetReg, left, right);
        genProduceReg(treeNode);
        return;
    }

    if (op2->isContainedIntOrIImmed())
    {
        //genConsumeReg(op1);
        if (op1->GetRegNum() != targetReg)
            emit->emitIns_R_R(INS_lgr, EA_PTRSIZE, targetReg, op1->GetRegNum());
        regNumber r = emit->emitInsBinary(ins, emitTypeSize(treeNode), treeNode, op2);
        assert(r == targetReg);

        // For a 64-bit AND with a 32-bit immediate
        if (treeNode->OperIs(GT_AND) && ((emitTypeSize(treeNode) == EA_8BYTE) || (emitTypeSize(treeNode) == EA_BYREF)))
        {
            uint64_t uimm = static_cast<uint64_t>(op2->AsIntConCommon()->IconValue());
            uint32_t h32 = static_cast<uint32_t>(uimm >> 32);
            if (h32 != 0xFFFFFFFFU)
            {
                emit->emitIns_R_I(INS_nihf, EA_8BYTE, targetReg, h32);
            }
        }
    }
    else
    {
        instruction ins2 = ins3RegTo2Reg(ins);
        if ((ins2 != INS_invalid) && ((targetReg == op1->GetRegNum()) || ((targetReg == op2->GetRegNum()) && treeNode->OperIsCommutative())))
        {
            regNumber src = targetReg == op1->GetRegNum() ? op2->GetRegNum() : op1->GetRegNum();
            emit->emitIns_R_R(ins2, emitTypeSize(treeNode), targetReg, src);
        }
        else
        {
            regNumber r = emit->emitInsTernary(ins, emitTypeSize(treeNode), treeNode, op1, op2);
            assert(r == targetReg);
        }
    }
    genProduceReg(treeNode);
}

static inline bool isImmed(GenTree* treeNode)
{
    assert(treeNode->OperIsBinary());

    if (treeNode->gtGetOp2()->isContainedIntOrIImmed())
    {
        return true;
    }

    return false;
}

void CodeGen::genCodeForCompare(GenTreeOp* tree)
{
    regNumber targetReg = tree->GetRegNum();
    GenTree*  op1 = tree->gtOp1;
    GenTree*  op2 = tree->gtOp2;

    var_types op1Type = genActualType(op1->TypeGet());

    instruction cmpIns;
    emitAttr cmpSize;
    
    if (op2->isContained() && op2->IsCnsIntOrI())
    {
        ssize_t imm = op2->AsIntCon()->gtIconVal;
        bool isUnsigned = (tree->gtFlags & GTF_UNSIGNED) != 0;
        cmpSize = EA_ATTR(genTypeSize(op1Type));
        if (isUnsigned)
            cmpIns = (cmpSize == EA_8BYTE) ? INS_clgfi : INS_clfi;
        else if (imm >= -32768 && imm <= 32767)
	    cmpIns = (cmpSize == EA_8BYTE) ? INS_cgfi : INS_chi;
	    else
            cmpIns = (cmpSize == EA_8BYTE) ? INS_cgfi : INS_cfi;
        GetEmitter()->emitIns_R_I(cmpIns, cmpSize, op1->GetRegNum(), imm);
    }
    else if (varTypeIsFloating(op1Type))
    {
        cmpIns = (op1Type == TYP_FLOAT) ? INS_cebr : INS_cdbr;
        cmpSize = (op1Type == TYP_FLOAT) ? EA_4BYTE : EA_8BYTE;
        GetEmitter()->emitIns_R_R(cmpIns, cmpSize, op1->GetRegNum(), op2->GetRegNum());
    }
    else
    {
        cmpSize = EA_ATTR(genTypeSize(op1Type));
        bool isUnsigned = (tree->gtFlags & GTF_UNSIGNED) != 0;
        if (cmpSize == EA_8BYTE)
            cmpIns = isUnsigned ? INS_clgr : INS_cgr;
        else
            cmpIns = isUnsigned ? INS_clr : INS_cr;
            GetEmitter()->emitIns_R_R(cmpIns, cmpSize, op1->GetRegNum(), op2->GetRegNum());
    }

    if (targetReg != REG_NA)
    {
        // cr sets CC but doesn't modify registers.
        // lgfi does NOT alter CC, so CC from cr is preserved.
        //
        // Sequence to materialize 0/1:
        //   lgfi  targetReg, 1       ; assume true
        //   brcl  <cond>, +1instr   ; if condition met, skip the "load 0"
        //   lgfi  targetReg, 0       ; condition not met, set to 0
        instruction branchIns;
        switch (tree->OperGet())
        {
            case GT_GT: branchIns = INS_bgt; break;
            case GT_EQ: branchIns = INS_beq; break;
            case GT_NE: branchIns = INS_bne; break;
            case GT_LE: branchIns = INS_ble; break;
            case GT_LT: branchIns = INS_blt; break;
            case GT_GE: branchIns = INS_bge; break;
            default: unreached();
        }
        BasicBlock* skipLabel = genCreateTempLabel();
        GetEmitter()->emitIns_R_I(INS_lgfi, EA_4BYTE, targetReg, 1, INS_OPTS_NONE,
                                  INS_SCALABLE_OPTS_NONE DEBUGARG(0) DEBUGARG(GTF_EMPTY));
        GetEmitter()->emitIns_J(branchIns, skipLabel);
        GetEmitter()->emitIns_R_I(INS_lgfi, EA_4BYTE, targetReg, 0, INS_OPTS_NONE,
                                  INS_SCALABLE_OPTS_NONE DEBUGARG(0) DEBUGARG(GTF_EMPTY));
        genDefineInlineTempLabel(skipLabel);
        genProduceReg(tree);
    }
}

void CodeGen::genCodeForJTrue(GenTreeOp* jtrue)
{
    assert(compiler->compCurBB->KindIs(BBJ_COND));

    GenTree*  op  = jtrue->gtGetOp1();
    regNumber reg = genConsumeReg(op);

    GetEmitter()->emitIns_R_I(INS_lgfi, EA_4BYTE, REG_R0, 0);
    GetEmitter()->emitIns_R_R(INS_cr, EA_4BYTE, reg, REG_R0);
    inst_JMP(EJ_ne, compiler->compCurBB->GetTrueTarget());

    BasicBlock* falseTarget = compiler->compCurBB->GetFalseTarget();
    if (!compiler->compCurBB->CanRemoveJumpToTarget(falseTarget, compiler))
    {
        inst_JMP(EJ_jmp, falseTarget);
    }
}

//------------------------------------------------------------------------
// genGetInsForOper: Return instruction encoding of the operation tree.
//
instruction CodeGen::genGetInsForOper(GenTree* treeNode)
{
    var_types  type = treeNode->TypeGet();
    genTreeOps oper = treeNode->OperGet();
    emitAttr   attr  = emitActualTypeSize(treeNode);
    bool       isImm = false;

    instruction ins = INS_break;
    if (varTypeIsFloating(type))
        return CodeGen::ins_MathOp(oper, type);


    switch (oper)
    {
        case GT_ADD:
            isImm = isImmed(treeNode);
            if (isImm)
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_agfi;
                }
                else
                {
                    assert(attr == EA_4BYTE);
                    ins = INS_afi;
                }
            }
            else
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_agrk;
                }
                else
                {
                    assert(attr == EA_4BYTE);
                    ins = INS_ark;
                }
            }
            break;

        case GT_SUB:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_sgrk;
            }
            else
            {
                assert(attr == EA_4BYTE);
                ins = INS_srk;
            }
            break;

        case GT_MOD:
        case GT_DIV:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_dsgr;
            }
            else
            {
                assert(attr == EA_4BYTE);
                ins = INS_dr;
            }
            break;

        case GT_UMOD:
        case GT_UDIV:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_dlgr;
            }
            else
            {
                assert(attr == EA_4BYTE);
                ins = INS_dlr;
            }
            break;


        case GT_MUL:
            isImm = isImmed(treeNode);
            if (isImm)
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_msgfi;
                }
                else
                {
                    ins = INS_msfi;
                }
            }
            else
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_msgrkc;
                }
                else
                {
                    ins = INS_mul;
                }
            }
            break;

        case GT_NEG:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_lcgr;
            }
            else
            {
                assert(attr == EA_4BYTE);
                ins = INS_lcr;
            }
            break;

        case GT_NOT:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_nogrk;
            }
            else
            {
                assert(attr == EA_4BYTE);
                ins = INS_nork;
            }
            break;

        case GT_AND:
            isImm = isImmed(treeNode);
            if (isImm)
            {
                ins = INS_nilf;
            }
            else
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_ngrk;
                }
                else
                {
                    ins = INS_nrk;
                }
            }
            break;

        case GT_AND_NOT:
            assert(!isImmed(treeNode));
            ins = INS_ncrk;
            break;

        case GT_OR:
            isImm = isImmed(treeNode);
            if (isImm)
            {
                ins = INS_oill;
            }
            else
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_ork;
                }
                else
                {
                    ins = INS_ogrk;
                }
            }
            break;

        case GT_XOR:
            isImm = isImmed(treeNode);
            if (isImm)
            {
                ins = INS_xihf;
            }
            else
            {
                if ((attr == EA_8BYTE) || (attr == EA_BYREF))
                {
                    ins = INS_xgrk;
                }
                else
                {
                    ins = INS_xrk;
                }
            }
            break;

        case GT_LSH:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_sllg;
            }
            else
            {
                ins = INS_sllk;
            }
            break;

        case GT_RSH:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_srag;
            }
            else
            {
                ins = INS_srak;
            }
            break;

        case GT_RSZ:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_srlg;
            }
            else
            {
                ins = INS_srlk;
            }
            break;

        case GT_ROL:
        case GT_ROR:
            if ((attr == EA_8BYTE) || (attr == EA_BYREF))
            {
                ins = INS_rllg;
            }
            else
            {
                ins = INS_rll;
            }
            break;

        default:
            NYI("Unhandled oper in genGetInsForOper() - integer");
            unreached();
            break;
    }
    return ins;
}

//------------------------------------------------------------------------
// genLeaInstruction: Produce code for a GT_LEA node.
//
// Arguments:
//    lea - the node
//
void CodeGen::genLeaInstruction(GenTreeAddrMode* lea)
{
    genConsumeOperands(lea);
    emitter* emit   = GetEmitter();
    int      offset = lea->Offset();
    regNumber targetReg = lea->GetRegNum();
    if (lea->HasBase() && lea->HasIndex())
    {
        GenTree* memBase = lea->Base();
        GenTree* index   = lea->Index();
        DWORD scale;
        assert(isPow2(lea->gtScale));
        BitScanForward(&scale, lea->gtScale);
        // target = base + index*scale
        genScaledAdd(EA_PTRSIZE, targetReg, memBase->GetRegNum(), index->GetRegNum(), scale);
        if (offset != 0)
        {
            // target = target + offset
            emit->emitIns_R_R_I(INS_lay, EA_PTRSIZE, targetReg, targetReg, offset);
        }
    }
    else if (lea->HasBase())
    {
        GenTree* memBase = lea->Base();
        if (offset != 0)
        {
            emit->emitIns_R_R_I(INS_lay, EA_PTRSIZE, targetReg, memBase->GetRegNum(), offset);
        }
        else
        {
            if (targetReg != memBase->GetRegNum())
            {
                emit->emitIns_R_R(INS_lgr, EA_PTRSIZE, targetReg, memBase->GetRegNum());
            }
        }
    }
    else if (lea->HasIndex())
    {
        assert(!"We shouldn't see a baseless address computation during CodeGen for s390x");
    }
    genProduceReg(lea);
}

#ifdef FEATURE_SIMD
//------------------------------------------------------------------------
// genSIMDSplitReturn: Generates code for returning a fixed-size SIMD type that lives
//                     in a single register, but is returned in multiple registers.
//
// Arguments:
//    src         - The source of the return
//    retTypeDesc - The return type descriptor.
//
void CodeGen::genSIMDSplitReturn(GenTree* src, ReturnTypeDesc* retTypeDesc)
{
    _ASSERTE(!"NYI");
    // TODO-S390X: only reached when both FEATURE_SIMD and FEATURE_MULTIREG_RET are enabled
    // (both off today). Needed only if the s390x ABI returns a SIMD value in several registers;
    // if it returns it in one vector register, this function can be removed.
}
#endif // FEATURE_SIMD
//------------------------------------------------------------------------
// genSaveCalleeSavedRegistersHelp: Save the callee-saved registers in 'regsToSaveMask' to the stack frame
// in the function prolog.
//
// Integer registers are stored with 'stg' in register number order, starting at 'lowestCalleeSavedOffset'
// from SP. Floating-point registers are stored with 'std' in register number order, starting at the
// hard-coded offset 128 (inside the 160-byte register save area).
//
// Arguments:
//    regsToSaveMask          - The mask of callee-saved registers to save. If empty, this function does nothing.
//    lowestCalleeSavedOffset - The offset from SP at which the first integer register is stored.
//
void CodeGen::genSaveCalleeSavedRegistersHelp(regMaskTP regsToSaveMask, int lowestCalleeSavedOffset)
{
    if (regsToSaveMask == 0)
    {
        return;
    }
    // The FP and RA are not in RBM_CALLEE_SAVED.
    assert(!(regsToSaveMask & (~RBM_CALLEE_SAVED)));
    assert(lowestCalleeSavedOffset >= 0);

    emitter*  emit         = GetEmitter();
    int       regNum       = FIRST_INT_CALLEE_SAVED;
    regMaskTP regsMask     = regsToSaveMask & RBM_INT_CALLEE_SAVED;
    uint64_t  maskSaveRegs = (uint64_t)regsMask.getLow() >> FIRST_INT_CALLEE_SAVED;
    do
    {
        if (maskSaveRegs & 1)
        {
            emit->emitIns_R_R_I(INS_stg, EA_8BYTE, (regNumber)regNum, REG_SP, lowestCalleeSavedOffset);
            //compiler->unwindSaveReg((regNumber)regNum, lowestCalleeSavedOffset);
            lowestCalleeSavedOffset += REGSIZE_BYTES;
        }
        maskSaveRegs >>= 1;
        regNum += 1;
    } while (maskSaveRegs != 0);

    regsMask     = regsToSaveMask & RBM_FLT_CALLEE_SAVED;
    maskSaveRegs = (uint64_t)regsMask.getLow() >> FIRST_FLT_CALLEE_SAVED;
    regNum       = FIRST_FLT_CALLEE_SAVED;
    lowestCalleeSavedOffset = 128;
    do
    {
        if (maskSaveRegs & 1)
        {
            emit->emitIns_R_R_I(INS_std, EA_8BYTE, (regNumber)regNum, REG_SP, lowestCalleeSavedOffset);
            //compiler->unwindSaveReg((regNumber)regNum, lowestCalleeSavedOffset);
            lowestCalleeSavedOffset += REGSIZE_BYTES;
        }
        maskSaveRegs >>= 1;
        regNum += 1;
    } while (maskSaveRegs != 0);
}

                                                                                                                              
//------------------------------------------------------------------------
// genPushCalleeSavedRegisters: Push any callee-saved registers we have used.
//
// Arguments (arm64):
//    initReg        - A scratch register (that gets set to zero on some platforms).
//    pInitRegZeroed - OUT parameter. *pInitRegZeroed is set to 'true' if this method sets initReg register to zero,
//                     'false' if initReg was set to a non-zero value, and left unchanged if initReg was not touched.
//
void CodeGen::genPushCalleeSavedRegisters()
{
	assert(compiler->compGeneratingProlog);

	regMaskTP rsPushRegs = regSet.rsGetModifiedCalleeSavedRegsMask();
	regSet.rsMaskCalleeSaved = rsPushRegs;
#ifdef DEBUG
	JITDUMP("Frame info. #outsz=%d; #framesz=%d; LclFrameSize=%d;\n", unsigned(compiler->lvaOutgoingArgSpaceSize),
        genTotalFrameSize(), compiler->compLclFrameSize);

	if (compiler->compCalleeRegsPushed != genCountBits(regSet.rsMaskCalleeSaved))
	{
		printf("Error: unexpected number of callee-saved registers to push. Expected: %d. Got: %d ",
			compiler->compCalleeRegsPushed, genCountBits(rsPushRegs | RBM_SPBASE | RBM_LR));
		dspRegMask(rsPushRegs | RBM_SPBASE | RBM_LR);
		printf("\n");
		assert(compiler->compCalleeRegsPushed == genCountBits(rsPushRegs | RBM_SPBASE | RBM_LR));
	}

	if (verbose)
	{
		regMaskTP maskSaveRegsFloat = rsPushRegs & RBM_ALLFLOAT;
		regMaskTP maskSaveRegsInt   = rsPushRegs & ~maskSaveRegsFloat;
		 printf("Save float regs: ");
       		 dspRegMask(maskSaveRegsFloat);
       		 printf("\n");
       		 printf("Save int   regs: ");
       		 dspRegMask(maskSaveRegsInt);
       		 printf("\n");
	}
#endif // DEBUG
	int totalFrameSize = genTotalFrameSize();
	int leftFrameSize  = 0;
	int localFrameSize = compiler->compLclFrameSize;

	// previous stack pointer symbol, used for EH-funclets. looks irrelevant in the latest codebase
	if (compiler->lvaPSPSym != BAD_VAR_NUM)
	{
		localFrameSize -= TARGET_POINTER_SIZE;
	}
	if ((compiler->lvaMonAcquired != BAD_VAR_NUM) && !compiler->opts.IsOSR())
	{
		localFrameSize -= TARGET_POINTER_SIZE;
	}
#ifdef DEBUG
    if (compiler->opts.disAsm)
    {
        printf("Frame info. #outsz=%d; #framesz=%d; lcl=%d\n", unsigned(compiler->lvaOutgoingArgSpaceSize),
               genTotalFrameSize(), localFrameSize);
    }
#endif
	int FP_offset = localFrameSize;
	//TO-DO: take care of unwinding.

	//prologue according to the Z-ABI

	//push callee-saved registers (stores in callers frame), store r11-FP, r14-RA and r15-SP in any case
	GetEmitter()->emitIns_R_R_R_I(INS_stmg, EA_PTRSIZE, REG_FP, REG_SP, REG_SPBASE, 88);
	GetEmitter()->emitIns_R_R(INS_lgr, EA_PTRSIZE, REG_FP, REG_SP);
	genSaveCalleeSavedRegistersHelp(rsPushRegs, 16);

	//decrement the stack according to the framesize
	GetEmitter()->emitIns_R_R_I(INS_lay, EA_PTRSIZE, REG_SP, REG_SPBASE, -totalFrameSize);

	//opt:store the previous stack pointer into the back-chain slot
	GetEmitter()->emitIns_R_R_I(INS_stg, EA_PTRSIZE, REG_FP, REG_SPBASE, 0);
	GetEmitter()->emitIns_R_R(INS_lgr, EA_PTRSIZE, REG_FP, REG_SP);

	//opt:set up GOT (do we do things related to PIC in jit?)

	//set up frame pointer, take a look for alloca stuff (how does this happen in coreclr?)
	

}

/*****************************************************************************
 *
 *  Generates code for a function epilog.
 *
 *  Please consult the "debugger team notification" comment in genFnProlog().
 */

void CodeGen::genFnEpilog(BasicBlock* block)
{
#ifdef DEBUG
    if (verbose)
        printf("*************** In genFnEpilog()\n");
#endif // DEBUG

    ScopedSetVariable<bool> _setGeneratingEpilog(&compiler->compGeneratingEpilog, true);

    VarSetOps::Assign(compiler, gcInfo.gcVarPtrSetCur, GetEmitter()->emitInitGCrefVars);
    gcInfo.gcRegGCrefSetCur = GetEmitter()->emitInitGCrefRegs;
    gcInfo.gcRegByrefSetCur = GetEmitter()->emitInitByrefRegs;

#ifdef DEBUG
    if (compiler->opts.dspCode)
        printf("\n__epilog:\n");

    if (verbose)
    {
        printf("gcVarPtrSetCur=%s ", VarSetOps::ToString(compiler, gcInfo.gcVarPtrSetCur));
        dumpConvertedVarSet(compiler, gcInfo.gcVarPtrSetCur);
        printf(", gcRegGCrefSetCur=");
        printRegMaskInt(gcInfo.gcRegGCrefSetCur);
        GetEmitter()->emitDispRegSet(gcInfo.gcRegGCrefSetCur);
        printf(", gcRegByrefSetCur=");
        printRegMaskInt(gcInfo.gcRegByrefSetCur);
        GetEmitter()->emitDispRegSet(gcInfo.gcRegByrefSetCur);
        printf("\n");
    }
#endif // DEBUG

    bool jmpEpilog = block->HasFlag(BBF_HAS_JMP);

    GenTree* lastNode = block->lastNode();

    // Method handle and address info used in case of jump epilog
    CORINFO_METHOD_HANDLE methHnd = nullptr;
    CORINFO_CONST_LOOKUP  addrInfo;
    addrInfo.addr       = nullptr;
    addrInfo.accessType = IAT_VALUE;

    if (jmpEpilog && lastNode->gtOper == GT_JMP)
    {
        methHnd = (CORINFO_METHOD_HANDLE)lastNode->AsVal()->gtVal1;
        compiler->info.compCompHnd->getFunctionEntryPoint(methHnd, &addrInfo);
    }

    compiler->unwindBegEpilog();

    //genPopCalleeSavedRegistersAndFreeLclFrame(jmpEpilog);

    if (jmpEpilog)
    {
        //SetHasTailCalls(true);

        noway_assert(block->KindIs(BBJ_RETURN));
        noway_assert(block->GetFirstLIRNode() != nullptr);

        /* figure out what jump we have */
        GenTree* jmpNode = lastNode;
#if !FEATURE_FASTTAILCALL
        noway_assert(jmpNode->gtOper == GT_JMP);
#else  // FEATURE_FASTTAILCALL
       // armarch
       // If jmpNode is GT_JMP then gtNext must be null.
       // If jmpNode is a fast tail call, gtNext need not be null since it could have embedded stmts.
        noway_assert((jmpNode->gtOper != GT_JMP) || (jmpNode->gtNext == nullptr));

        // Could either be a "jmp method" or "fast tail call" implemented as epilog+jmp
        noway_assert((jmpNode->gtOper == GT_JMP) ||
                     ((jmpNode->gtOper == GT_CALL) && jmpNode->AsCall()->IsFastTailCall()));

        // The next block is associated with this "if" stmt
        if (jmpNode->gtOper == GT_JMP)
#endif // FEATURE_FASTTAILCALL
        {
            // Simply emit a jump to the methodHnd. This is similar to a call so we can use
            // the same descriptor with some minor adjustments.
            assert(methHnd != nullptr);
            assert(addrInfo.addr != nullptr);
	    // TODO-S390X: GT_JMP epilog is not implemented yet. The jump to 'addrInfo' must be
            // emitted here after the callee-saved registers are restored.
            _ASSERTE(!"NYI");
        }
#if FEATURE_FASTTAILCALL
        else
        {
            genCallInstruction(jmpNode->AsCall());
        }
#endif // FEATURE_FASTTAILCALL
    }
    else
    {
	int totalFrameSize = genTotalFrameSize();
        regNumber lmgBase = compiler->compLocallocUsed ? REG_FPBASE : REG_SPBASE;
        GetEmitter()->emitIns_R_R_R_I(INS_lmg, EA_PTRSIZE, REG_FP, REG_SP, lmgBase, totalFrameSize + 88);
        inst_RV(INS_ret, REG_LR, TYP_I_IMPL);
        compiler->unwindReturn(REG_LR);
    }

    compiler->unwindEndEpilog();
}

//-----------------------------------------------------------------------------------
// genProfilingLeaveCallback: Generate the profiling function leave or tailcall callback.
// Technically, this is not part of the epilog; it is called when we are generating code for a GT_RETURN node.
//
// Arguments:
//     helper - which helper to call. Either CORINFO_HELP_PROF_FCN_LEAVE or CORINFO_HELP_PROF_FCN_TAILCALL
//
// Return Value:
//     None
//
void CodeGen::genProfilingLeaveCallback(unsigned helper)
{
    _ASSERTE(!"NYI");
}

/*****************************************************************************
 *
 *  Generates code for an EH funclet epilog.
 *
 *  See the description of frame shapes at genFuncletProlog().
 */

void CodeGen::genFuncletEpilog()
{
#ifdef DEBUG
    if (verbose)
        printf("*************** In genFuncletEpilog()\n");
#endif
    ScopedSetVariable<bool> _setGeneratingEpilog(&compiler->compGeneratingEpilog, true);
    compiler->unwindBegEpilog();

    GetEmitter()->emitIns_R_R_R_I(INS_lmg, EA_PTRSIZE, REG_R6, REG_SP, REG_SPBASE,
                                  48 - genFuncletInfo.fiSpDelta);
    inst_RV(INS_ret, REG_LR, TYP_I_IMPL);

    compiler->unwindEndEpilog();
}

//------------------------------------------------------------------------
// genFloatToIntCast: Generate code to cast float/double to int/long
//
// Arguments:
//    treeNode - The GT_CAST node
//
// Return Value:
//    None.
//
// Assumptions:
//    Cast is a non-overflow conversion.
//    The treeNode must have an assigned register.
//    SrcType=float/double and DstType= int32/uint32/int64/uint64
//
void CodeGen::genFloatToIntCast(GenTree* treeNode)
{
    // we don't expect to see overflow detecting float/double --> int type conversions here
    // as they should have been converted into helper calls by front-end.
    assert(treeNode->OperGet() == GT_CAST);
    assert(!treeNode->gtOverflow());

    regNumber targetReg = treeNode->GetRegNum();
    assert(genIsValidIntReg(targetReg)); // Must be a valid int reg.

    GenTree* op1 = treeNode->AsOp()->gtOp1;
    assert(!op1->isContained());                  // Cannot be contained
    assert(genIsValidFloatReg(op1->GetRegNum())); // Must be a valid float reg.

    var_types dstType = treeNode->CastToType();
    var_types srcType = op1->TypeGet();
    assert(varTypeIsFloating(srcType) && !varTypeIsFloating(dstType));

    // We should never see a dstType whose size is neither EA_4BYTE or EA_8BYTE
    // For conversions to small types (byte/sbyte/int16/uint16) from float/double,
    // we expect the front-end or lowering phase to have generated two levels of cast.
    //
    emitAttr dstSize = EA_ATTR(genTypeSize(dstType));
    noway_assert((dstSize == EA_4BYTE) || (dstSize == EA_8BYTE));

    instruction ins;

    if (varTypeIsUnsigned(dstType))
    {
        if (srcType == TYP_DOUBLE)
        {
            if (dstSize == EA_4BYTE)
            {
                ins = INS_clfdbr;
            }
            else
            {
                assert(dstSize == EA_8BYTE);
                ins = INS_clgdbr;
            }
        }
        else
        {
            assert(srcType == TYP_FLOAT);
            if (dstSize == EA_4BYTE)
            {
                ins = INS_clfebr;
            }
            else
            {
                assert(dstSize == EA_8BYTE);
                ins = INS_clgebr;
            }
        }
    }

    else
    {
        if (srcType == TYP_DOUBLE)
        {
            if (dstSize == EA_4BYTE)
            {
                ins = INS_cfdbr;
            }
            else
            {
                assert(dstSize == EA_8BYTE);
                ins = INS_cgdbr;
            }
        }
        else
        {
            assert(srcType == TYP_FLOAT);
            if (dstSize == EA_4BYTE)
            {
                ins = INS_cfebr;
            }
            else
            {
                assert(dstSize == EA_8BYTE);
                ins = INS_cgebr;
            }
        }
    }

    genConsumeOperands(treeNode->AsOp());

    GetEmitter()->emitIns_R_R(ins, dstSize, treeNode->GetRegNum(), op1->GetRegNum());

    genProduceReg(treeNode);
}

/*****************************************************************************
 *
 *  Capture the information used to generate the funclet prologs and epilogs.
 *  Note that all funclet prologs are identical, and all funclet epilogs are
 *  identical (per type: filters are identical, and non-filters are identical).
 *  Thus, we compute the data used for these just once.
 *
 *  See genFuncletProlog() for more information about the prolog/epilog sequences.
 */

void CodeGen::genCaptureFuncletPrologEpilogInfo()
{
    if (!compiler->ehAnyFunclets())
        return;

    assert(isFramePointerUsed());

    // The frame size and offsets must be finalized
    assert(compiler->lvaDoneFrameLayout == Compiler::FINAL_FRAME_LAYOUT);
    unsigned frameSize = roundUp(S390X_REG_SAVE_AREA_SIZE + compiler->lvaOutgoingArgSpaceSize, (unsigned)STACK_ALIGN);

    genFuncletInfo.fiSpDelta = -(int)frameSize;
    JITDUMP("TODO-S390X: genCaptureFuncletPrologEpilogInfo is not implemented\n");
}

//------------------------------------------------------------------------
// genInstrWithConstant: emit 'ins reg1, reg2, imm'. If the immediate cannot be
// encoded directly, compute 'reg2 + imm' in 'tmpReg' and use that as the base.
//
//     lgfi/lghi tmpReg, imm
//     agr       tmpReg, reg2
//     ins       reg1, 0(tmpReg)
//
// Arguments:
//    ins                 - instruction
//    attr                - operation size and GC attribute
//    reg1, reg2          - first and second register operands
//    imm                 - immediate value (third operand when it fits)
//    tmpReg              - temp register to use when the 'imm' doesn't fit. Can be REG_NA
//                          if caller knows for certain the constant will fit.
//    inUnwindRegion      - true if we are in a prolog/epilog region with unwind codes.
//                          Default: false.
//
// Return Value:
//    returns true if the immediate was small enough to be encoded inside instruction. If not,
//    returns false meaning the immediate was too large and tmpReg was used and modified.
//
bool CodeGen::genInstrWithConstant(instruction ins,
                                   emitAttr    attr,
                                   regNumber   reg1,
                                   regNumber   reg2,
                                   ssize_t     imm,
                                   regNumber   tmpReg,
                                   bool        inUnwindRegion /* = false */)
{
    bool     immFitsInIns = false;
    emitAttr size         = EA_SIZE(attr);

    // TODO-S390X: decide which displacement ranges 'ins' can encode directly. Until
    // then every immediate takes the tmpReg path below.

    if (immFitsInIns)
    {
        // generate a single instruction that encodes the immediate directly
        GetEmitter()->emitIns_R_R_I(ins, attr, reg1, reg2, imm);
    }
    else
    {
        // caller can specify REG_NA  for tmpReg, when it "knows" that the immediate will always fit
        assert(tmpReg != REG_NA);

        // generate two or more instructions

        // first we load the immediate into tmpReg
        instGen_Set_Reg_To_Imm(EA_PTRSIZE, tmpReg, imm);
        regSet.verifyRegUsed(tmpReg);
        GetEmitter()->emitIns_R_R(INS_agr, EA_PTRSIZE, tmpReg, reg2);

	// TODO-S390X: when 'inUnwindRegion' is true, the extra instructions above must be
        // reported to the unwinder (the Arm code calls compiler->unwindPadding() here).

        // generate the instruction with tmpReg as the base and a zero displacement
        GetEmitter()->emitIns_R_R_I(ins, attr, reg1, tmpReg, 0);
    }
    return immFitsInIns;
}

//---------------------------------------------------------------------
// genCallerSPtoFPdelta - return the offset from Caller-SP to the frame pointer.
// This number is going to be negative, since the Caller-SP is at a higher
// address than the frame pointer.
//
// There must be a frame pointer to call this function!

int CodeGenInterface::genCallerSPtoFPdelta() const
{
    _ASSERTE(!"NYI");
}


void CodeGen::genEHCatchRet(BasicBlock* block)
{
    GetEmitter()->emitIns_R_L(INS_larl, EA_PTRSIZE, block->GetTarget(), REG_INTRET);
}

//-----------------------------------------------------------------------------
// genZeroInitFrame: Zero-initialize the local stack frame
//
// Arguments:
//    frameSize      - The size of the frame to zero
//    initReg        - Register to use for initialization
//    pInitRegZeroed - OUT parameter: set to 'true' if initReg is zeroed
//
void CodeGen::genZeroInitFrame(unsigned frameSize, regNumber initReg, bool* pInitRegZeroed)
{
    assert(frameSize > 0);

    regNumber rZero = REG_R0;
    regNumber rAddr = (initReg != REG_NA) ? initReg : REG_R1;
    regNumber rTmpAddr = (rAddr != REG_R1) ? REG_R1 : REG_R2;

    // Zero out r0: xgr r0, r0
    GetEmitter()->emitIns_R_R(INS_xgr, EA_8BYTE, rZero, rZero);

    // Get frame start address: lay rAddr, 0(r15)
    GetEmitter()->emitIns_R_R_I(INS_lay, EA_PTRSIZE, rAddr, REG_SPBASE, 0);

    // Simple approach: Just store zeros in a loop (unrolled)
    unsigned numDoubleWords = frameSize / 8;
    unsigned remainder = frameSize % 8;

    // Unroll stores for efficiency
    for (unsigned i = 0; i < numDoubleWords; i++)
    {
        // stg r0, offset(rAddr)
        GetEmitter()->emitIns_R_R_I(INS_stg, EA_8BYTE, rZero, rAddr, i * 8);
    }

    // Handle remainder with individual byte stores if needed
    if (remainder > 0)
    {
        unsigned offset = numDoubleWords * 8;
        for (unsigned i = 0; i < remainder; i++)
        {
            // stc r0, offset(rAddr) - store single byte
            GetEmitter()->emitIns_R_R_I(INS_stc, EA_1BYTE, rZero, rAddr, offset + i);
        }
    }

    if (pInitRegZeroed != nullptr)
    {
        *pInitRegZeroed = (initReg == rZero);
    }
}
//-----------------------------------------------------------------------------
// genLclHeap: Dynamic memory allocation on stack frame
//
// Moves r15 down by (aligned size + RSA + outgoing arg area) and
// returns the address just above the save/outgoing area, so calls made after the
// localloc cannot overwrite the buffer. The back-chain is copied to the new r15.
//
void CodeGen::genLclHeap(GenTree* tree)
{
    assert(tree->OperIs(GT_LCLHEAP));
    assert(compiler->compLocallocUsed);

    GenTree*  size      = tree->AsOp()->gtOp1;
    emitter*  emit      = GetEmitter();
    regNumber targetReg = tree->GetRegNum();

    noway_assert((genActualType(size->gtType) == TYP_INT) || (genActualType(size->gtType) == TYP_I_IMPL));
    noway_assert(isFramePointerUsed());
    noway_assert(genStackLevel == 0);

    const ssize_t frameBelow = S390X_REG_SAVE_AREA_SIZE + (ssize_t)compiler->lvaOutgoingArgSpaceSize;

    if (size->IsCnsIntOrI())
    {
        assert(size->isContained());
        size_t amount = size->AsIntCon()->gtIconVal;

        if (amount == 0)
        {
            emit->emitIns_R_I(INS_lgfi, EA_8BYTE, targetReg, 0);
            genProduceReg(tree);
            return;
        }

        // Round size up to a multiple of STACK_ALIGN (8) so SP stays 8-byte aligned.
        ssize_t alignedSize = (ssize_t)AlignUp(amount, STACK_ALIGN);

        // Read old backchain from 0(SP) before adjusting SP.
        emit->emitIns_R_R_I(INS_lg, EA_8BYTE, targetReg, REG_SPBASE, 0);

        emit->emitIns_R_I(INS_agfi, EA_8BYTE, REG_SPBASE, -(int)alignedSize);

        // Store preserved caller backchain at new 0(SP).
        emit->emitIns_R_R_I(INS_stg, EA_8BYTE, targetReg, REG_SPBASE, 0);

        emit->emitIns_R_R(INS_lgr, EA_8BYTE, targetReg, REG_SPBASE);
        emit->emitIns_R_I(INS_agfi, EA_8BYTE, targetReg, (int)frameBelow);

        // Zero out memory using XC.
        if (compiler->info.compInitMem)
        {
            if (alignedSize <= 4095)
            {
                int offset = 0;
                while (offset < (int)alignedSize)
                {
                    int chunkLen = ((int)alignedSize - offset > 256) ? 256 : ((int)alignedSize - offset);
                    emit->emitIns_SS(INS_xc, chunkLen, targetReg, offset, targetReg, offset);
                    offset += chunkLen;
                }
            }
            else
            {
                // For large sizes (> 4095), zero in a loop stepping the pointer with disp 0.
                size_t chunks = alignedSize / 256;
                size_t leftover  = alignedSize % 256;

                if (chunks > 0)
                {
                    BasicBlock* loop   = genCreateTempLabel();
                    regNumber   cntReg = internalRegisters.Extract(tree);
                    emit->emitIns_R_I(INS_lgfi, EA_8BYTE, cntReg, chunks);

                    genDefineTempLabel(loop);
                    emit->emitIns_SS(INS_xc, 256, targetReg, 0, targetReg, 0);
                    emit->emitIns_R_I(INS_aghi, EA_8BYTE, targetReg, 256);
                    emit->emitIns_R_I(INS_aghi, EA_8BYTE, cntReg, -1);
                    emit->emitIns_R_I(INS_cgfi, EA_8BYTE, cntReg, 0);
                    inst_JMP(EJ_ne, loop);
                }

                // Zero any remaining trailing bytes (remainder < 256 bytes)
                if (leftover > 0)
                {
                    emit->emitIns_SS(INS_xc, leftover, targetReg, 0, targetReg, 0);
                }
                // Compute buffer (SP + frameBelow).
                emit->emitIns_R_R(INS_lgr, EA_8BYTE, targetReg, REG_SPBASE);
                emit->emitIns_R_I(INS_agfi, EA_8BYTE, targetReg, (int)frameBelow);
            }
        }
    }
    else
    {
        regNumber   sizeReg    = genConsumeReg(size);
        regNumber   alignedReg = internalRegisters.Extract(tree);
        BasicBlock* endLabel   = genCreateTempLabel();

        // Zero-extending a 32-bit value so the upper 32 bits are clean.
        emit->emitIns_R_R(size->TypeIs(TYP_INT) ? INS_llgfr : INS_lgr, EA_8BYTE, alignedReg, sizeReg);

        emit->emitIns_R_I(INS_lgfi, EA_8BYTE, targetReg, 0);
        emit->emitIns_R_I(INS_cgfi, EA_8BYTE, alignedReg, 0);
        inst_JMP(EJ_eq, endLabel);

        // alignedReg = (size + 7) & ~7.
        emit->emitIns_R_I(INS_agfi, EA_8BYTE, alignedReg, 7);
        emit->emitIns_R_I(INS_nill, EA_8BYTE, alignedReg, 0xFFF8);

        // Read old backchain from 0(SP) before adjusting SP.
        emit->emitIns_R_R_I(INS_lg, EA_8BYTE, targetReg, REG_SPBASE, 0);

        emit->emitIns_R_R(INS_sgr, EA_8BYTE, REG_SPBASE, alignedReg);

        // Store preserved caller backchain at new 0(SP).
        emit->emitIns_R_R_I(INS_stg, EA_8BYTE, targetReg, REG_SPBASE, 0);

        // Zero out memory using hardware XC loop.
        if (compiler->info.compInitMem)
        {
            BasicBlock* loop = genCreateTempLabel();

            emit->emitIns_R_R(INS_lgr, EA_8BYTE, targetReg, REG_SPBASE);
            emit->emitIns_R_I(INS_agfi, EA_8BYTE, targetReg, (int)frameBelow);

            genDefineTempLabel(loop);
            emit->emitIns_SS(INS_xc, 8, targetReg, 0, targetReg, 0);
            emit->emitIns_R_I(INS_aghi, EA_8BYTE, targetReg, 8);
            emit->emitIns_R_I(INS_aghi, EA_8BYTE, alignedReg, -8);
            emit->emitIns_R_I(INS_cgfi, EA_8BYTE, alignedReg, 0);
            inst_JMP(EJ_ne, loop);
        }

        emit->emitIns_R_R(INS_lgr, EA_8BYTE, targetReg, REG_SPBASE);
        emit->emitIns_R_I(INS_agfi, EA_8BYTE, targetReg, (int)frameBelow);
        genDefineTempLabel(endLabel);
    }

    genProduceReg(tree);
}
//-----------------------------------------------------------------------------
// genAllocLclFrame: Allocate the local stack frame for s390x architecture
//
// Arguments:
//    frameSize     - The size of the stack frame to allocate
//    initReg       - Register to use for initialization (if needed)
//    pInitRegZeroed - OUT parameter: set to 'true' if initReg is zeroed
//
// Notes:
//    For s390x (IBM z/Architecture):
//    - Stack pointer is r15
//    - Stack grows downward (toward lower addresses)
//    - ABI requires 160-byte register save area at top of frame
//    - Frame must be 8-byte aligned
//    - Large frames may require probing for stack overflow detection
//
void CodeGen::genAllocLclFrame(unsigned frameSize, regNumber initReg, bool* pInitRegZeroed, regMaskTP maskArgRegsLiveIn)
{
    assert(compiler->compGeneratingProlog);

    if (frameSize == 0)
    {
        return;
    }

    // Ensure frame size is properly aligned (8-byte alignment for s390x)
    assert((frameSize % 8) == 0);

    const target_size_t pageSize = compiler->eeGetPageSize();

    // For s390x, we need to consider:
    // 1. Small frames (< 4KB): Direct allocation using LAY instruction
    // 2. Medium frames (4KB - 32KB): Use AGHI/LGHI + AGR
    // 3. Large frames (> 32KB): Require stack probing

    if (frameSize < pageSize)
    {
        GetEmitter()->emitIns_R_R_I(INS_lay, EA_PTRSIZE, REG_SPBASE, REG_SPBASE, -(int)frameSize);
        // Emit unwind info for stack allocation
        compiler->unwindAllocStack(frameSize);
    }
    else
    {
    // Large frame: Stack probing required
    // Unroll the probing since emitter doesn't support inline loops

    regNumber rTemp = (initReg != REG_NA) ? initReg : REG_R0;
    regNumber rProbe = REG_R1;

    // Copy SP to probe register: lgr r1, r15
    GetEmitter()->emitIns_R_R(INS_lgr, EA_8BYTE, rProbe, REG_SPBASE);

    // Calculate number of pages to probe
    unsigned numPages = (frameSize + pageSize - 1) / pageSize;

    // Unroll the probing loop - emit probe instruction for each page
    for (unsigned i = 0; i < numPages; i++)
    {
        // Move probe pointer down one page: aghi r1, -4096
        GetEmitter()->emitIns_R_I(INS_aghi, EA_8BYTE, rProbe, -(int)pageSize);

        // Touch the page (store to trigger fault if guard page): stg r0, 0(r1)
        GetEmitter()->emitIns_R_R_I(INS_stg, EA_8BYTE, REG_R0, rProbe, 0);
    }

    // Final stack pointer allocation
    if (frameSize <= 32768)
    {
        // Use aghi for small frames: aghi r15, -frameSize
        GetEmitter()->emitIns_R_I(INS_aghi, EA_8BYTE, REG_SPBASE, -(int)frameSize);
    }
    else
    {
        // Use lgfi + agr for larger frames
        GetEmitter()->emitIns_R_I(INS_lgfi, EA_8BYTE, rTemp, -(int)frameSize);
        GetEmitter()->emitIns_R_R(INS_agr, EA_8BYTE, REG_SPBASE, rTemp);
    }

    // Emit unwind information
    //compiler->unwindAllocStack(frameSize);

    if (pInitRegZeroed != nullptr)
    {
        *pInitRegZeroed = false; // Register was used, not zeroed
    }
    }

    // If we need to zero-initialize the frame (for security or correctness)
    if (compiler->info.compInitMem)
    {
        genZeroInitFrame(frameSize, initReg, pInitRegZeroed);
    }
}

//------------------------------------------------------------------------
// genIntToFloatCast: Generate code to cast an int/long to float/double
//
// Arguments:
//    treeNode - The GT_CAST node
//
// Return Value:
//    None.
//
// Assumptions:
//    Cast is a non-overflow conversion.
//    The treeNode must have an assigned register.
//    SrcType= int32/uint32/int64/uint64 and DstType=float/double.
//
void CodeGen::genIntToFloatCast(GenTree* treeNode)
{
    // int type --> float/double conversions are always non-overflow ones
    assert(treeNode->OperGet() == GT_CAST);
    assert(!treeNode->gtOverflow());

    regNumber targetReg = treeNode->GetRegNum();
    assert(genIsValidFloatReg(targetReg));

    GenTree* op1 = treeNode->AsOp()->gtOp1;
    assert(!op1->isContained());                // Cannot be contained
    assert(genIsValidIntReg(op1->GetRegNum())); // Must be a valid int reg.

    var_types dstType = treeNode->CastToType();
    var_types srcType = genActualType(op1->TypeGet());
    assert(!varTypeIsFloating(srcType) && varTypeIsFloating(dstType));

    // force the srcType to unsigned if GT_UNSIGNED flag is set
    if (treeNode->gtFlags & GTF_UNSIGNED)
    {
        srcType = varTypeToUnsigned(srcType);
    }

    // We should never see a srcType whose size is neither EA_4BYTE or EA_8BYTE
    emitAttr srcSize = EA_ATTR(genTypeSize(srcType));
    noway_assert((srcSize == EA_4BYTE) || (srcSize == EA_8BYTE));

    instruction ins;
    if (varTypeIsUnsigned(srcType))
    {
        if (dstType == TYP_DOUBLE)
        {
            if (srcSize == EA_4BYTE)
            {
                ins = INS_cdlfbr;
            }
            else
            {
                assert(srcSize == EA_8BYTE);
                ins = INS_cdlgbr;
            }
        }
        else
        {
            assert(dstType == TYP_FLOAT);
            if (srcSize == EA_4BYTE)
            {
                ins = INS_celfbr;
            }
            else
            {
                assert(srcSize == EA_8BYTE);
                ins = INS_celgbr;
            }
        }
    }
    else
    {
        if (dstType == TYP_DOUBLE)
        {
            if (srcSize == EA_4BYTE)
            {
                ins = INS_cdfbr;
            }
            else
            {
                assert(srcSize == EA_8BYTE);
                ins = INS_cdgbr;
            }
        }
        else
        {
            assert(dstType == TYP_FLOAT);
            if (srcSize == EA_4BYTE)
            {
                ins = INS_cefbr;
            }
            else
            {
                assert(srcSize == EA_8BYTE);
                ins = INS_cegbr;
            }
        }
    }

    genConsumeOperands(treeNode->AsOp());

    GetEmitter()->emitIns_R_R(ins, emitActualTypeSize(dstType), treeNode->GetRegNum(), op1->GetRegNum());

    genProduceReg(treeNode);
}

//------------------------------------------------------------------------
// genSetPSPSym: store the PSPSym (Previous Stack Pointer Symbol) in the prolog.
//
// Arguments:
//    initReg        - A scratch register that may be used and clobbered.
//    pInitRegZeroed - OUT parameter. Set to false if initReg was clobbered.
//
// TODO-S390X: not implemented. The shared prolog calls this for every method with
// EH (lvaPSPSym is allocated for them), so it must not assert. Implement it together
// with the funclet prolog/epilog.
//
void CodeGen::genSetPSPSym(regNumber initReg, bool* pInitRegZeroed)
{    
    JITDUMP("TODO-S390X: genSetPSPSym is not implemented\n");
    return;
}

//-----------------------------------------------------------------------------
// genZeroInitFrameUsingBlockInit: architecture-specific helper for genZeroInitFrame in the case
// `genUseBlockInit` is set.
//
// Arguments:
//    untrLclHi      - (Untracked locals High-Offset)  The upper bound offset at which the zero init
//                                                     code will end initializing memory (not inclusive).
//    untrLclLo      - (Untracked locals Low-Offset)   The lower bound at which the zero init code will
//                                                     start zero initializing memory.
//    initReg        - A scratch register (that gets set to zero on some platforms).
//    pInitRegZeroed - OUT parameter. *pInitRegZeroed is set to 'true' if this method sets initReg register to zero,
//                     'false' if initReg was set to a non-zero value, and left unchanged if initReg was not touched.
//
void CodeGen::genZeroInitFrameUsingBlockInit(int untrLclHi, int untrLclLo, regNumber initReg, bool* pInitRegZeroed)
{
    assert(compiler->compGeneratingProlog);
    assert(genUseBlockInit);
    assert(untrLclHi > untrLclLo);

    regNumber zeroReg  = genGetZeroReg(initReg, pInitRegZeroed);
    regNumber frameReg = genFramePointerReg();
    // Scratch for out-of-range displacements; must not clobber the zero register
    regNumber rTmpAddr = (zeroReg != REG_R1) ? REG_R1 : REG_R2;
    int       offset  = untrLclLo;

    // Emit zero store via RXY (stg/sty/stcy). If the displacement is outside the
    // encodable 20-bit signed range, materialize FP+offset in a temp and store at disp 0.
    auto emitZeroStore = [&](instruction ins, emitAttr attr, int offs) {
        if (emitter::emitIns_valid_imm_for_ldst_offset(offs, attr))
        {
            GetEmitter()->emitIns_R_R_I(ins, attr, zeroReg, frameReg, offs);
            return;
        }
        if (rTmpAddr == initReg)
        {
            *pInitRegZeroed = false;
        }
        instGen_Set_Reg_To_Imm(EA_PTRSIZE, rTmpAddr, offs);
        GetEmitter()->emitIns_R_R(INS_agr, EA_PTRSIZE, rTmpAddr, frameReg);
        GetEmitter()->emitIns_R_R_I(ins, attr, zeroReg, rTmpAddr, 0);
    };


     // Replace the STG/STY/STCY loops with XC.
     // XC D(L,FP),D(FP) zeroes L bytes at FP+D by XOR-ing with itself.
     // One XC handles up to 256 bytes → 2 descriptors for 448 bytes max.
     // No scratch registers needed — pure memory operation.
     while (offset < untrLclHi)
     {
         int remaining = untrLclHi - offset;
         int chunkLen  = (remaining > 256) ? 256 : remaining;
         assert(offset >= 0 && offset <= 4095); // 12-bit displacement
         GetEmitter()->emitIns_SS(INS_xc, chunkLen, frameReg, offset, frameReg, offset);
         offset += chunkLen;
     }

    if ((offset + (int)sizeof(int)) <= untrLclHi)
    {
        GetEmitter()->emitIns_R_R_I(INS_sty, EA_4BYTE, zeroReg, genFramePointerReg(), offset);
        offset += sizeof(int);
    }

    while (offset < untrLclHi)
    {
        GetEmitter()->emitIns_R_R_I(INS_stcy, EA_1BYTE, zeroReg, genFramePointerReg(), offset);
        offset++;
    }
}


//---------------------------------------------------------------------
// genSPtoFPdelta - return offset from the stack pointer (Initial-SP) to the frame pointer. The frame pointer
// will point to the saved frame pointer slot (i.e., there will be frame pointer chaining).
//
int CodeGenInterface::genSPtoFPdelta() const
{
    _ASSERTE(!"NYI");
}
/*
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XX                                                                           XX
XX                           End Prolog / Epilog                             XX
XX                                                                           XX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
*/

BasicBlock* CodeGen::genCallFinally(BasicBlock* block)
{
    assert(block->KindIs(BBJ_CALLFINALLY));

    BasicBlock* const nextBlock = block->Next();

    // Generate a call to the finally, like this:
    //      mov         x0,qword ptr [fp + 10H] / sp    // Load x0 with PSPSym, or sp if PSPSym is not used
    //      bl          finally-funclet
    //      b           finally-return                  // Only for non-retless finally calls
    // The 'b' can be a NOP if we're going to the next block.


    if (block->HasFlag(BBF_RETLESS_CALL))
    {
        GetEmitter()->emitIns_J(INS_brasl, block->GetTarget());

        // We have a retless call, and the last instruction generated was a call.
        // If the next block is in a different EH region (or is the end of the code
        // block), then we need to generate a breakpoint here (since it will never
        // get executed) to get proper unwind behavior.


        if ((nextBlock == nullptr) || !BasicBlock::sameEHRegion(block, nextBlock))
        {
            instGen(INS_BREAKPOINT); // This should never get executed
        }

        return block;
    }
    else
    {
        // Because of the way the flowgraph is connected, the liveness info for this one instruction
        // after the call is not (can not be) correct in cases where a variable has a last use in the
        // handler.  So turn off GC reporting once we execute the call and reenable after the jmp/nop
        GetEmitter()->emitDisableGC();
        GetEmitter()->emitIns_J(INS_brasl, block->GetTarget());

        // Now go to where the finally funclet needs to return to.
        BasicBlock* const finallyContinuation = nextBlock->GetFinallyContinuation();
        if (nextBlock->NextIs(finallyContinuation) && !compiler->fgInDifferentRegions(nextBlock, finallyContinuation))
        {
            // Fall-through.
            // TODO-S390X-CQ: Can we get rid of this instruction, and just have the call return directly
            // to the next instruction? This would depend on stack walking from within the finally
            // handler working without this instruction being in this special EH region.
            instGen(INS_nop);
        }
        else
        {
            inst_JMP(EJ_jmp, finallyContinuation);
        }

        GetEmitter()->emitEnableGC();

        return nextBlock;
    }
}


/*****************************************************************************
 *  Emit a call to a helper function.
 *
 */

void CodeGen::genEmitHelperCall(unsigned helper, int argSize, emitAttr retSize, regNumber callTargetReg /*= REG_NA */)
{
    void* addr  = nullptr;
    void* pAddr = nullptr;

    emitter::EmitCallType callType = emitter::EC_FUNC_TOKEN;
    addr                           = compiler->compGetHelperFtn((CorInfoHelpFunc)helper, &pAddr);
    regNumber callTarget           = REG_NA;

    if (addr == nullptr)
    {
        // This is call to a runtime helper.
        // adrp x, [reloc:rel page addr]
        // add x, x, [reloc:page offset]        // ldr x, [x]
        // br x

        if (callTargetReg == REG_NA)
        {
            // If a callTargetReg has not been explicitly provided, we will use REG_DEFAULT_HELPER_CALL_TARGET, but
            // this is only a valid assumption if the helper call is known to kill REG_DEFAULT_HELPER_CALL_TARGET.
            callTargetReg = REG_DEFAULT_HELPER_CALL_TARGET;
        }

        regMaskTP callTargetMask = genRegMask(callTargetReg);
        regMaskTP callKillSet    = compiler->compHelperCallKillSet((CorInfoHelpFunc)helper);

        // assert that all registers in callTargetMask are in the callKillSet
        noway_assert((callTargetMask & callKillSet) == callTargetMask);

        callTarget = callTargetReg;

        // adrp + add with relocations will be emitted
        instGen_Set_Reg_To_Imm(EA_PTR_DSP_RELOC, callTarget,
                                   (ssize_t)pAddr, INS_FLAGS_DONT_CARE DEBUGARG((size_t)compiler->eeFindHelper(helper))
                                       DEBUGARG(GTF_ICON_METHOD_HDL));
        GetEmitter()->emitIns_R_R_I(INS_lg, EA_PTRSIZE, callTarget, callTarget, 0);
        callType = emitter::EC_INDIR_R;
    }

    GetEmitter()->emitIns_Call(callType, compiler->eeFindHelper(helper), INDEBUG_LDISASM_COMMA(nullptr) addr, argSize,
                               retSize MULTIREG_HAS_SECOND_GC_RET_ONLY_ARG(EA_UNKNOWN), gcInfo.gcVarPtrSetCur, gcInfo.gcRegGCrefSetCur,
                               gcInfo.gcRegByrefSetCur, DebugInfo(), callTarget, /* ireg */
                               REG_NA, 0, 0,                                     /* xreg, xmul, disp */
                               false                                             /* isJump */
    );

    regMaskTP killMask = compiler->compHelperCallKillSet((CorInfoHelpFunc)helper);
    regSet.verifyRegistersUsed(killMask);
}

//  move an immediate value into an integer register
void CodeGen::instGen_Set_Reg_To_Imm(emitAttr       size,
                                     regNumber      reg,                                     ssize_t        imm,
                                     insFlags flags DEBUGARG(size_t targetHandle) DEBUGARG(GenTreeFlags gtFlags))
{
    // reg cannot be a FP register
    assert(!genIsValidFloatReg(reg));

    if (!compiler->opts.compReloc)
    {
        size = EA_SIZE(size); // Strip any Reloc flags from size if we aren't doing relocs
    }

    if (EA_IS_RELOC(size))
    {
        // TODO-S390X: emit a relocatable load of 'imm'; this path currently emits nothing.
        //GetEmitter()->emitIns_R_AI(INS_adrp, size, reg, imm DEBUGARG(targetHandle) DEBUGARG(gtFlags));
    }
    else
    {
	if (imm == (ssize_t)(int32_t)imm)
        {
            // Value fits in 32-bit signed range: lgfi sign-extends to 64 bits
            GetEmitter()->emitIns_R_I(INS_lgfi, size, reg, imm, INS_OPTS_NONE,
                                      INS_SCALABLE_OPTS_NONE DEBUGARG(targetHandle) DEBUGARG(gtFlags));
        }
        else
        {
            // 64-bit value: use IIHF (high 32 bits) + IILF (low 32 bits)
            uint64_t val = (uint64_t)imm;
            GetEmitter()->emitIns_R_I(INS_iihf, EA_8BYTE, reg, (ssize_t)(val >> 32), INS_OPTS_NONE,
                                      INS_SCALABLE_OPTS_NONE DEBUGARG(targetHandle) DEBUGARG(gtFlags));
            GetEmitter()->emitIns_R_I(INS_iilf, EA_8BYTE, reg, (ssize_t)(val & 0xFFFFFFFF), INS_OPTS_NONE,
                                      INS_SCALABLE_OPTS_NONE DEBUGARG(0) DEBUGARG(GTF_EMPTY));
        }
    }
    
    regSet.verifyRegUsed(reg);
}


//-----------------------------------------------------------------------------------
// genProfilingEnterCallback: Generate the profiling function enter callback.
//
// Arguments:
//     initReg        - register to use as scratch register
//     pInitRegZeroed - OUT parameter. *pInitRegZeroed set to 'false' if 'initReg' is
//                      set to non-zero value after this call.
//
// Return Value:
//     None
//
void CodeGen::genProfilingEnterCallback(regNumber initReg, bool* pInitRegZeroed)
{
    if (!compiler->compIsProfilerHookNeeded())
    {
         return;
    }
    _ASSERTE(!"NYI");
}

//---------------------------------------------------------------------
// genCallerSPtoInitialSPdelta - return the offset from Caller-SP to Initial SP.
//
// This number will be negative.

int CodeGenInterface::genCallerSPtoInitialSPdelta() const
{
    _ASSERTE(!"NYI");
}

//---------------------------------------------------------------------
// genTotalFrameSize - return the total size of the stack frame, including local size,
// callee-saved register size, etc.
//
// Return value:
//    Total frame size
//

int CodeGenInterface::genTotalFrameSize() const
{
    // For varargs functions, we home all the incoming register arguments. They are not
    // included in the compCalleeRegsPushed count. This is like prespill on ARM32, but
    // since we don't use "push" instructions to save them, we don't have to do the
    // save of these varargs register arguments as the first thing in the prolog.

    assert(!IsUninitialized(compiler->compCalleeRegsPushed));

    int totalFrameSize = 160 + compiler->compLclFrameSize;

    assert(totalFrameSize >= 0);
    return totalFrameSize;
}


// clang-format off
/*****************************************************************************
 *
 *  Generates code for an EH funclet prolog.
 *
 *  Funclets have the following incoming arguments:
 *
 *      catch:          x0 = the exception object that was caught (see GT_CATCH_ARG)
 *      filter:         x0 = the exception object to filter (see GT_CATCH_ARG), x1 = CallerSP of the containing function
 *      finally/fault:  none
 *
 *  Funclets set the following registers on exit:
 *
 *      catch:          x0 = the address at which execution should resume (see BBJ_EHCATCHRET)
 *      filter:         x0 = non-zero if the handler should handle the exception, zero otherwise (see GT_RETFILT)
 *      finally/fault:  none
 *
 *  The ARM64 funclet prolog sequence is one of the following (Note: #framesz is total funclet frame size,
 *  including everything; #outsz is outgoing argument space. #framesz must be a multiple of 16):
 *
 *  Frame type 1:
 *     For #outsz == 0 and #framesz <= 512:
 *     stp fp,lr,[sp,-#framesz]!    ; establish the frame (predecrement by #framesz), save FP/LR
 *     stp x19,x20,[sp,#xxx]        ; save callee-saved registers, as necessary
 *
 *  The funclet frame is thus:
 *
 *      |                       |
 *      |-----------------------|
 *      |  incoming arguments   |
 *      +=======================+ <---- Caller's SP
 *      |      OSR padding      | // If required
 *      |-----------------------|
 *      |  Varargs regs space   | // Only for varargs main functions; 64 bytes
 *      |-----------------------|
 *      |Callee saved registers | // multiple of 8 bytes
 *      |-----------------------|
 *      |    MonitorAcquired    | // 8 bytes; for synchronized methods
  *      |-----------------------|
 *      |        PSP slot       | // 8 bytes (omitted in NativeAOT ABI)
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the whole frame 16 byte aligned.
 *      |-----------------------|
 *      |      Saved FP, LR     | // 16 bytes
 *      |-----------------------| <---- Ambient SP
 *      |       |               |
 *      ~       | Stack grows   ~
 *      |       | downward      |
 *              V
 *
 *  Frame type 2:
 *     For #outsz != 0 and #framesz <= 512:
 *     sub sp,sp,#framesz           ; establish the frame
 *     stp fp,lr,[sp,#outsz]        ; save FP/LR.
 *     stp x19,x20,[sp,#xxx]        ; save callee-saved registers, as necessary
 *
 *  The funclet frame is thus:
 *
 *      |                       |
 *      |-----------------------|
 *      |  incoming arguments   |
 *      +=======================+ <---- Caller's SP
 *      |      OSR padding      | // If required
 *      |-----------------------|
 *      |  Varargs regs space   | // Only for varargs main functions; 64 bytes
 *      |-----------------------|
 *      |Callee saved registers | // multiple of 8 bytes
 *      |-----------------------|
 *      |    MonitorAcquired    | // 8 bytes; for synchronized methods
 *      |-----------------------|
 *      |        PSP slot       | // 8 bytes (omitted in NativeAOT ABI)
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the whole frame 16 byte aligned.
 *      |-----------------------|
 *      |-----------------------|
 *      |      Saved FP, LR     | // 16 bytes
 *      |-----------------------|
 *      |   Outgoing arg space  | // multiple of 8 bytes
 *      |-----------------------| <---- Ambient SP
 *      |       |               |
 *      ~       | Stack grows   ~
 *      |       | downward      |
 *              V
 *
 *  Frame type 3:
 *     For #framesz > 512:
 *     stp fp,lr,[sp,- (#framesz - #outsz)]!    ; establish the frame, save FP/LR
 *                                              ; note that it is guaranteed here that (#framesz - #outsz) <= 240
 *     stp x19,x20,[sp,#xxx]                    ; save callee-saved registers, as necessary
 *     sub sp,sp,#outsz                         ; create space for outgoing argument space
 *
 *  The funclet frame is thus:
 *
 *      |                       |
 *      |-----------------------|
 *      |  incoming arguments   |
 *      +=======================+ <---- Caller's SP
 *      |      OSR padding      | // If required
 *      |-----------------------|
 *      |  Varargs regs space   | // Only for varargs main functions; 64 bytes
 *      |-----------------------|
 *      |Callee saved registers | // multiple of 8 bytes
 *      |-----------------------|
 *      |    MonitorAcquired    | // 8 bytes; for synchronized methods
 *      |-----------------------|
 *      |        PSP slot       | // 8 bytes (omitted in NativeAOT ABI)
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the first SP subtraction 16 byte aligned
 *      |-----------------------|
 *      |      Saved FP, LR     | // 16 bytes <-- SP after first adjustment (points at saved FP)
 *      |-----------------------|
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the whole frame 16 byte aligned (specifically, to 16-byte align the outgoing argument space).
 *      |-----------------------|
 *      |   Outgoing arg space  | // multiple of 8 bytes
 *      |-----------------------| <---- Ambient SP (SP after second adjustment)
 *      |       |               |
 *      ~       | Stack grows   ~
 *      |       | downward      |
 *              V
 *
 * Both #1 and #2 only change SP once. That means that there will be a maximum of one alignment slot needed. For the general case, #3,
 * it is possible that we will need to add alignment to both changes to SP, leading to 16 bytes of alignment. Remember that the stack
 * pointer needs to be 16 byte aligned at all times. The size of the PSP slot plus callee-saved registers space is a maximum of 240 bytes:
 *
 *     FP,LR registers
 *     10 int callee-saved register x19-x28
 *     8 float callee-saved registers v8-v15
 *     8 saved integer argument registers x0-x7, if varargs function
 *     1 PSP slot
 *     1 alignment slot or monitor acquired slot
 *     == 30 slots * 8 bytes = 240 bytes.
 *
 * The outgoing argument size, however, can be very large, if we call a function that takes a large number of
 * arguments (note that we currently use the same outgoing argument space size in the funclet as for the main
 * function, even if the funclet doesn't have any calls, or has a much smaller, or larger, maximum number of
 * outgoing arguments for any call). In that case, we need to 16-byte align the initial change to SP, before
 * saving off the callee-saved registers and establishing the PSPsym, so we can use the limited immediate offset
 * encodings we have available, before doing another 16-byte aligned SP adjustment to create the outgoing argument
 * space. Both changes to SP might need to add alignment padding.
 *
 * In addition to the above "standard" frames, we also need to support a frame where the saved FP/LR are at the
 * highest addresses. This is to match the frame layout (specifically, callee-saved registers including FP/LR
 * and the PSPSym) that is used in the main function when a GS cookie is required due to the use of localloc.
 * (Note that localloc cannot be used in a funclet.) In these variants, not only has the position of FP/LR
 * changed, but where the alignment padding is placed has also changed.
 *
 *  Frame type 4 (variant of frame types 1 and 2):
 *     For #framesz <= 512:
 *     sub sp,sp,#framesz           ; establish the frame
 *     stp x19,x20,[sp,#xxx]        ; save callee-saved registers, as necessary
 *     stp fp,lr,[sp,#yyy]          ; save FP/LR.
 *     ; write PSPSym
 *
 *  The "#framesz <= 512" condition ensures that after we've established the frame, we can use "stp" with its
 *  maximum allowed offset (504) to save the callee-saved register at the highest address.
 *
 *  We use "sub" instead of folding it into the next instruction as a predecrement, as we need to write PSPSym
 *  at the bottom of the stack, and there might also be an alignment padding slot.
 *
 *  The funclet frame is thus:
 *
 *      |                       |
 *      |-----------------------|
 *      |  incoming arguments   |
 *      +=======================+ <---- Caller's SP
 *      |      OSR padding      | // If required
 *      |-----------------------|
 *      |  Varargs regs space   | // Only for varargs main functions; 64 bytes
 *      |-----------------------|
 *      |      Saved LR         | // 8 bytes
 *      |-----------------------|
 *      |      Saved FP         | // 8 bytes
 *      |-----------------------|
 *      |Callee saved registers | // multiple of 8 bytes
 *      |-----------------------|
 *      |    MonitorAcquired    | // 8 bytes; for synchronized methods
 *      |-----------------------|
 *      |        PSP slot       | // 8 bytes (omitted in NativeAOT ABI)
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the whole frame 16 byte aligned.
 *      |-----------------------|
 *      |   Outgoing arg space  | // multiple of 8 bytes (optional; if #outsz > 0)
 *      |-----------------------| <---- Ambient SP
 *      |       |               |
 *      ~       | Stack grows   ~
 *      |       | downward      |
 *              V
 *
 *  Frame type 5 (variant of frame type 3):
 *     For #framesz > 512:
 *     sub sp,sp,(#framesz - #outsz) ; establish part of the frame. Note that it is guaranteed here that (#framesz - #outsz) <= 240
 *     stp x19,x20,[sp,#xxx]        ; save callee-saved registers, as necessary
 *     stp fp,lr,[sp,#yyy]          ; save FP/LR.
 *     sub sp,sp,#outsz             ; create space for outgoing argument space
 *     ; write PSPSym
 *
 *  For large frames with "#framesz > 512", we must do one SP adjustment first, after which we can save callee-saved
 *  registers with up to the maximum "stp" offset of 504. Then, we can establish the rest of the frame (namely, the
 *  space for the outgoing argument space).
 *
 *  The funclet frame is thus:
 *
 *      |                       |
 *      |-----------------------|
 *      |  incoming arguments   |
 *      +=======================+ <---- Caller's SP
 *      |      OSR padding      | // If required
 *      |-----------------------|
 *      |  Varargs regs space   | // Only for varargs main functions; 64 bytes
 *      |-----------------------|
 *      |      Saved LR         | // 8 bytes
 *      |-----------------------|
 *      |      Saved FP         | // 8 bytes
 *      |-----------------------|
 *      |Callee saved registers | // multiple of 8 bytes
 *      |-----------------------|
 *      |    MonitorAcquired    | // 8 bytes; for synchronized methods
 *      |-----------------------|
 *      |        PSP slot       | // 8 bytes (omitted in NativeAOT ABI)
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the first SP subtraction 16 byte aligned <-- SP after first adjustment (points at alignment padding or PSP slot)
 *      |-----------------------|
 *      ~  alignment padding    ~ // To make the whole frame 16 byte aligned (specifically, to 16-byte align the outgoing argument space).
 *      |-----------------------|
 *      |   Outgoing arg space  | // multiple of 8 bytes
 *      |-----------------------| <---- Ambient SP (SP after second adjustment)
 *      |       |               |
 *      ~       | Stack grows   ~
 *      |       | downward      |
 *              V
 *
 * Note that in this case we might have 16 bytes of alignment that is adjacent. This is because we are doing 2 SP
 * subtractions, and each one must be aligned up to 16 bytes.
 *
 * Note that in all cases, the PSPSym is in exactly the same position with respect to Caller-SP, and that location is the same relative to Caller-SP
 * as in the main function.
 *
 * Funclets do not have varargs arguments. However, because the PSPSym must exist at the same offset from Caller-SP as in the main function, we
 * must add buffer space for the saved varargs argument registers here, if the main function did the same.
 *
 *     ; After this header, fill the PSP slot, for use by the VM (it gets reported with the GC info), or by code generation of nested filters.
 *     ; This is not part of the "OS prolog"; it has no associated unwind data, and is not reversed in the funclet epilog.
 *
 *     if (this is a filter funclet)
 *     {
 *          // x1 on entry to a filter funclet is CallerSP of the containing function:
 *          // either the main function, or the funclet for a handler that this filter is dynamically nested within.
 *          // Note that a filter can be dynamically nested within a funclet even if it is not statically within
 *          // a funclet. Consider:
 *          //
 *          //    try {
 *          //        try {
 *          //            throw new Exception();
 *          //        } catch(Exception) {
 *          //            throw new Exception();     // The exception thrown here ...
 *          //        }
 *          //    } filter {                         // ... will be processed here, while the "catch" funclet frame is still on the stack
 *          //    } filter-handler {
 *          //    }
 *          //
 *          // Because of this, we need a PSP in the main function anytime a filter funclet doesn't know whether the enclosing frame will
 *          // be a funclet or main function. We won't know any time there is a filter protecting nested EH. To simplify, we just always
 *          // create a main function PSP for any function with a filter.
 *
 *          ldr x1, [x1, #CallerSP_to_PSP_slot_delta]  ; Load the CallerSP of the main function (stored in the PSP of the dynamically containing funclet or function)
 *          str x1, [sp, #SP_to_PSP_slot_delta]        ; store the PSP
 *          add fp, x1, #Function_CallerSP_to_FP_delta ; re-establish the frame pointer
 *     }
 *     else
 *     {
 *          // This is NOT a filter funclet. The VM re-establishes the frame pointer on entry.
 *          // TODO-ARM64-CQ: if VM set x1 to CallerSP on entry, like for filters, we could save an instruction.
 *
 *          add x3, fp, #Function_FP_to_CallerSP_delta  ; compute the CallerSP, given the frame pointer. x3 is scratch.
 *          str x3, [sp, #SP_to_PSP_slot_delta]         ; store the PSP
 *     }
 *
 *  An example epilog sequence is then:
 *
 *     add sp,sp,#outsz             ; if any outgoing argument space
 *     ...                          ; restore callee-saved registers
 *     ldp x19,x20,[sp,#xxx]
 *     ldp fp,lr,[sp],#framesz
 *     ret lr
 *
 * See CodeGen::genPushCalleeSavedRegisters() for a description of the main function frame layout.
 * See Compiler::lvaAssignVirtualFrameOffsetsToLocals() for calculation of main frame local variable offsets.
 */
// clang-format on

void CodeGen::genFuncletProlog(BasicBlock* block)
{
#ifdef DEBUG
    if (verbose)
        printf("*************** In genFuncletProlog()\n");
#endif

    assert(block != NULL);
    assert(block->HasFlag(BBF_FUNCLET_BEG));

    ScopedSetVariable<bool> _setGeneratingProlog(&compiler->compGeneratingProlog, true);

    gcInfo.gcResetForBB();

    compiler->unwindBegProlog();
    GetEmitter()->emitIns_R_R_R_I(INS_stmg, EA_PTRSIZE, REG_R6, REG_SP, REG_SPBASE, 48);
    GetEmitter()->emitIns_R_R(INS_lgr, EA_PTRSIZE, REG_R1, REG_SPBASE);
    GetEmitter()->emitIns_R_R_I(INS_lay, EA_PTRSIZE, REG_SPBASE, REG_SPBASE, genFuncletInfo.fiSpDelta);
    GetEmitter()->emitIns_R_R_I(INS_stg, EA_PTRSIZE, REG_R1, REG_SPBASE, 0);

    compiler->unwindEndProlog();
#if 0
    regMaskTP maskSaveRegsFloat = genFuncletInfo.fiSaveRegs & RBM_ALLFLOAT;
    regMaskTP maskSaveRegsInt   = genFuncletInfo.fiSaveRegs & ~maskSaveRegsFloat;

    // Funclets must always save LR and FP, since when we have funclets we must have an FP frame.
    assert((maskSaveRegsInt & RBM_LR) != 0);
    assert((maskSaveRegsInt & RBM_FP) != 0);

    bool isFilter = (block->bbCatchTyp == BBCT_FILTER);

    regMaskTP maskArgRegsLiveIn;
    if (isFilter)
    {
        maskArgRegsLiveIn = RBM_R0 | RBM_R1;
    }
    else if ((block->bbCatchTyp == BBCT_FINALLY) || (block->bbCatchTyp == BBCT_FAULT))
    {
        maskArgRegsLiveIn = RBM_NONE;
    }
    else
    {
        maskArgRegsLiveIn = RBM_R0;
    }

    if (genFuncletInfo.fiFrameType == 1)
    {
        if (compiler->opts.IsOSR())
        {
            // With OSR we may see large values for fiSpDelta1.
            // We repurpose genAllocLclFram to do the necessary probing.
            bool scratchRegIsZero = false;
            genAllocLclFrame(-genFuncletInfo.fiSpDelta1, REG_SCRATCH, &scratchRegIsZero, maskArgRegsLiveIn);
            genStackPointerAdjustment(genFuncletInfo.fiSpDelta1, REG_SCRATCH, nullptr, /* reportUnwindData */ true);
            GetEmitter()->emitIns_R_R_R_I(INS_stp, EA_PTRSIZE, REG_FP, REG_LR, REG_SPBASE, 0);
            compiler->unwindSaveRegPair(REG_FP, REG_LR, 0);
        }
        else
        {
            GetEmitter()->emitIns_R_R_R_I(INS_stp, EA_PTRSIZE, REG_FP, REG_LR, REG_SPBASE, genFuncletInfo.fiSpDelta1,
                                          INS_OPTS_PRE_INDEX);
            compiler->unwindSaveRegPairPreindexed(REG_FP, REG_LR, genFuncletInfo.fiSpDelta1);
        }

        maskSaveRegsInt &= ~(RBM_LR | RBM_FP); // We've saved these now

        assert(genFuncletInfo.fiSpDelta2 == 0);
        assert(genFuncletInfo.fiSP_to_FPLR_save_delta == 0);
    }
    else if (genFuncletInfo.fiFrameType == 2)
    {
        // fiFrameType==2 constraints:
        assert(genFuncletInfo.fiSpDelta1 < 0);
        assert(genFuncletInfo.fiSpDelta1 >= -512);
        // generate sub SP,SP,imm
        genStackPointerAdjustment(genFuncletInfo.fiSpDelta1, REG_NA, nullptr, /* reportUnwindData */ true);

        assert(genFuncletInfo.fiSpDelta2 == 0);

        GetEmitter()->emitIns_R_R_R_I(INS_stp, EA_PTRSIZE, REG_FP, REG_LR, REG_SPBASE,
                                      genFuncletInfo.fiSP_to_FPLR_save_delta);
        compiler->unwindSaveRegPair(REG_FP, REG_LR, genFuncletInfo.fiSP_to_FPLR_save_delta);

        maskSaveRegsInt &= ~(RBM_LR | RBM_FP); // We've saved these now
    }
    else if (genFuncletInfo.fiFrameType == 3)
    {
        if (compiler->opts.IsOSR())
        {
            // With OSR we may see large values for fiSpDelta1
            // We repurpose genAllocLclFram to do the necessary probing.
            bool scratchRegIsZero = false;
            genAllocLclFrame(-genFuncletInfo.fiSpDelta1, REG_SCRATCH, &scratchRegIsZero, maskArgRegsLiveIn);
            genStackPointerAdjustment(genFuncletInfo.fiSpDelta1, REG_SCRATCH, nullptr, /* reportUnwindData */ true);
            GetEmitter()->emitIns_R_R_R_I(INS_stp, EA_PTRSIZE, REG_FP, REG_LR, REG_SPBASE, 0);
            compiler->unwindSaveRegPair(REG_FP, REG_LR, 0);
        }
        else
        {
            GetEmitter()->emitIns_R_R_R_I(INS_stp, EA_PTRSIZE, REG_FP, REG_LR, REG_SPBASE, genFuncletInfo.fiSpDelta1,
                                          INS_OPTS_PRE_INDEX);
            compiler->unwindSaveRegPairPreindexed(REG_FP, REG_LR, genFuncletInfo.fiSpDelta1);
        }

        maskSaveRegsInt &= ~(RBM_LR | RBM_FP); // We've saved these now
    }
    else if (genFuncletInfo.fiFrameType == 4)
    {
        // fiFrameType==4 constraints:
        assert(genFuncletInfo.fiSpDelta1 < 0);
        assert(genFuncletInfo.fiSpDelta1 >= -512);

        // generate sub SP,SP,imm
        genStackPointerAdjustment(genFuncletInfo.fiSpDelta1, REG_NA, nullptr, /* reportUnwindData */ true);

        assert(genFuncletInfo.fiSpDelta2 == 0);
    }
    else
    {
        assert(genFuncletInfo.fiFrameType == 5);

        if (compiler->opts.IsOSR())
        {
            // With OSR we may see large values for fiSpDelta1.
            // We repurpose genAllocLclFram to do the necessary probing.
            bool scratchRegIsZero = false;
            genAllocLclFrame(-genFuncletInfo.fiSpDelta1, REG_SCRATCH, &scratchRegIsZero, maskArgRegsLiveIn);
            genStackPointerAdjustment(genFuncletInfo.fiSpDelta1, REG_SCRATCH, nullptr, /* reportUnwindData */ true);
        }
        else
        {
            assert(genFuncletInfo.fiSpDelta1 < 0);
            assert(genFuncletInfo.fiSpDelta1 >= -240);
            genStackPointerAdjustment(genFuncletInfo.fiSpDelta1, REG_NA, nullptr, /* reportUnwindData */ true);
        }
    }

    int lowestCalleeSavedOffset = genFuncletInfo.fiSP_to_CalleeSave_delta +
                                  genFuncletInfo.fiSpDelta2; // We haven't done the second adjustment of SP yet (if any)
    genSaveCalleeSavedRegistersHelp(maskSaveRegsInt | maskSaveRegsFloat, lowestCalleeSavedOffset, 0);

    if ((genFuncletInfo.fiFrameType == 3) || (genFuncletInfo.fiFrameType == 5))
    {
        // Note that genFuncletInfo.fiSpDelta2 is always a non-positive value
        assert(genFuncletInfo.fiSpDelta2 <= 0);

        // generate sub SP,SP,imm
        if (genFuncletInfo.fiSpDelta2 < 0)
        {
            genStackPointerAdjustment(genFuncletInfo.fiSpDelta2, REG_R2, nullptr, /* reportUnwindData */ true);
        }
        else
        {
            // we will only see fiSpDelta2 == 0 for osr funclets
            assert(compiler->opts.IsOSR());
        }
    }

    // This is the end of the OS-reported prolog for purposes of unwinding
    compiler->unwindEndProlog();

    // If there is no PSPSym (NativeAOT ABI), we are done. Otherwise, we need to set up the PSPSym in the funclet frame.
    if (compiler->lvaPSPSym != BAD_VAR_NUM)
    {
        if (isFilter)
        {
            // This is the first block of a filter
            // Note that register x1 = CallerSP of the containing function
            // X1 is overwritten by the first Load (new callerSP)
            // X2 is scratch when we have a large constant offset

            // Load the CallerSP of the main function (stored in the PSP of the dynamically containing funclet or
            // function)
            genInstrWithConstant(INS_ldr, EA_PTRSIZE, REG_R1, REG_R1, genFuncletInfo.fiCallerSP_to_PSP_slot_delta,
                                 REG_R2, false);
            regSet.verifyRegUsed(REG_R1);

            // Store the PSP value (aka CallerSP)
            genInstrWithConstant(INS_str, EA_PTRSIZE, REG_R1, REG_SPBASE, genFuncletInfo.fiSP_to_PSP_slot_delta, REG_R2,
                                 false);

            // re-establish the frame pointer
            genInstrWithConstant(INS_add, EA_PTRSIZE, REG_FPBASE, REG_R1,
                                 genFuncletInfo.fiFunction_CallerSP_to_FP_delta, REG_R2, false);
        }
        else // This is a non-filter funclet
        {
            // X3 is scratch, X2 can also become scratch

            // compute the CallerSP, given the frame pointer. x3 is scratch.
            genInstrWithConstant(INS_add, EA_PTRSIZE, REG_R3, REG_FPBASE,
                                 -genFuncletInfo.fiFunction_CallerSP_to_FP_delta, REG_R2, false);
            regSet.verifyRegUsed(REG_R3);

            genInstrWithConstant(INS_str, EA_PTRSIZE, REG_R3, REG_SPBASE, genFuncletInfo.fiSP_to_PSP_slot_delta, REG_R2,
                                 false);
        }
    }
#endif
}
#endif // TARGET_S390X
