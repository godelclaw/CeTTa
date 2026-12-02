#include "library_math.h"
#include "decimal_integer.h"
#include <float.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(double)==8 && FLT_RADIX==2 && DBL_MANT_DIG==53 &&
               DBL_MIN_EXP==-1021 && DBL_MAX_EXP==1024,
               "binary64 decomposition requires IEEE754 binary64");

#define CETTA_MATH_MAX_SHIFT_BITS (UINT64_C(1) << 20)

static Atom *integer_refused(Arena *a,const char *reason) {
    return atom_expr2(a,atom_symbol(a,"IntegerDivmodRefusedV1"),atom_symbol(a,reason));
}
static Atom *bitwise_refused(Arena *a,const char *reason) {
    return atom_expr2(a,atom_symbol(a,"BitwiseRefusedV1"),atom_symbol(a,reason));
}
static bool is_exact_int_atom(const Atom *value) {
    return value && value->kind==ATOM_GROUNDED &&
        (value->ground.gkind==GV_INT || value->ground.gkind==GV_BIGINT);
}
#if CETTA_BUILD_WITH_GMP
static bool exact_integer(const Atom *value,mpz_t out) {
    if (!value || value->kind!=ATOM_GROUNDED) return false;
    if (value->ground.gkind==GV_BIGINT) return atom_bigint_get_mpz(value,out);
    if (value->ground.gkind!=GV_INT) return false;
    int64_t input=value->ground.ival;
    uint64_t magnitude=input<0 ? (uint64_t)(-(input+1))+1u : (uint64_t)input;
    mpz_import(out,1,-1,sizeof(magnitude),0,0,&magnitude);
    if (input<0) mpz_neg(out,out);
    return true;
}
#else
static bool exact_decint(const Atom *value,CettaDecInt *out) {
    if (!value || value->kind!=ATOM_GROUNDED) return false;
    if (value->ground.gkind==GV_INT) return cetta_decint_set_i64(out,value->ground.ival);
    if (value->ground.gkind==GV_BIGINT) return cetta_decint_set_text(out,atom_bigint_cstr(value));
    return false;
}
static Atom *atom_from_decint(Arena *a,const CettaDecInt *x) {
    int64_t small=0;
    if (cetta_decint_fits_i64(x,&small)) return atom_int(a,small);
    char *text=cetta_decint_text(x);
    if (!text) return bitwise_refused(a,"out-of-memory");
    Atom *result=atom_bigint(a,text);
    free(text);
    return result ? result : bitwise_refused(a,"out-of-memory");
}
#endif
static Atom *integer_divmod(Arena *a,Atom **args,uint32_t n) {
    if (n!=2) return integer_refused(a,"expected-integers");
#if CETTA_BUILD_WITH_GMP
    mpz_t left,right,quotient,remainder;mpz_inits(left,right,quotient,remainder,NULL);
    Atom *result;
    if (!exact_integer(args[0],left) || !exact_integer(args[1],right))
        result=integer_refused(a,"expected-integers");
    else if (!mpz_sgn(right)) result=integer_refused(a,"division-by-zero");
    else {
        mpz_fdiv_qr(quotient,remainder,left,right);
        result=atom_expr3(a,atom_symbol(a,"IntegerDivmodV1"),
            atom_bigint_from_mpz(a,quotient),atom_bigint_from_mpz(a,remainder));
    }
    mpz_clears(left,right,quotient,remainder,NULL);return result;
#else
    if (!args[0] || !args[1] || args[0]->kind!=ATOM_GROUNDED || args[1]->kind!=ATOM_GROUNDED ||
        args[0]->ground.gkind!=GV_INT || args[1]->ground.gkind!=GV_INT)
        return integer_refused(a,"expected-integers");
    int64_t left=args[0]->ground.ival,right=args[1]->ground.ival;
    if (!right) return integer_refused(a,"division-by-zero");
    if (left==INT64_MIN && right==-1) return integer_refused(a,"requires-gmp");
    int64_t quotient=left/right,remainder=left%right;
    if (remainder && ((remainder<0)!=(right<0))) { --quotient;remainder+=right; }
    return atom_expr3(a,atom_symbol(a,"IntegerDivmodV1"),atom_int(a,quotient),atom_int(a,remainder));
#endif
}

typedef enum {
    MATH_BIT_AND,
    MATH_BIT_OR,
    MATH_BIT_XOR,
} MathBitBinaryOp;

static Atom *bitwise_binary(Arena *a,MathBitBinaryOp op,Atom **args,uint32_t n) {
    if (n!=2 || !is_exact_int_atom(args[0]) || !is_exact_int_atom(args[1]))
        return bitwise_refused(a,"expected-integers");
    if (args[0]->ground.gkind==GV_INT && args[1]->ground.gkind==GV_INT) {
        int64_t x=args[0]->ground.ival,y=args[1]->ground.ival;
        int64_t r=op==MATH_BIT_AND ? (x & y) : op==MATH_BIT_OR ? (x | y) : (x ^ y);
        return atom_int(a,r);
    }
#if CETTA_BUILD_WITH_GMP
    mpz_t left,right,out;mpz_inits(left,right,out,NULL);
    Atom *result;
    if (!exact_integer(args[0],left) || !exact_integer(args[1],right))
        result=bitwise_refused(a,"expected-integers");
    else {
        if (op==MATH_BIT_AND) mpz_and(out,left,right);
        else if (op==MATH_BIT_OR) mpz_ior(out,left,right);
        else mpz_xor(out,left,right);
        result=atom_bigint_from_mpz(a,out);
    }
    mpz_clears(left,right,out,NULL);
    return result;
#else
    CettaDecInt left,right,out;
    cetta_decint_init(&left);cetta_decint_init(&right);cetta_decint_init(&out);
    Atom *result;
    CettaDecIntBitOp dop=op==MATH_BIT_AND ? CETTA_DECINT_AND
        : op==MATH_BIT_OR ? CETTA_DECINT_OR : CETTA_DECINT_XOR;
    if (!exact_decint(args[0],&left) || !exact_decint(args[1],&right))
        result=bitwise_refused(a,"expected-integers");
    else if (!cetta_decint_bitwise(&out,dop,&left,&right))
        result=bitwise_refused(a,"out-of-memory");
    else
        result=atom_from_decint(a,&out);
    cetta_decint_free(&left);cetta_decint_free(&right);cetta_decint_free(&out);
    return result;
#endif
}

static Atom *bitwise_not(Arena *a,Atom **args,uint32_t n) {
    if (n!=1 || !is_exact_int_atom(args[0]))
        return bitwise_refused(a,"expected-integers");
    if (args[0]->ground.gkind==GV_INT)
        return atom_int(a,~args[0]->ground.ival);
#if CETTA_BUILD_WITH_GMP
    mpz_t val,out;mpz_inits(val,out,NULL);
    Atom *result;
    if (!exact_integer(args[0],val)) result=bitwise_refused(a,"expected-integers");
    else { mpz_com(out,val); result=atom_bigint_from_mpz(a,out); }
    mpz_clears(val,out,NULL);
    return result;
#else
    CettaDecInt val,out,one={(uint32_t[]){1u},1u,false};
    cetta_decint_init(&val);cetta_decint_init(&out);
    Atom *result;
    if (!exact_decint(args[0],&val)) result=bitwise_refused(a,"expected-integers");
    else if (!cetta_decint_add(&out,&val,&one) || !cetta_decint_neg(&out,&out))
        result=bitwise_refused(a,"out-of-memory");
    else result=atom_from_decint(a,&out);
    cetta_decint_free(&val);cetta_decint_free(&out);
    return result;
#endif
}

static Atom *bitwise_shift(Arena *a,bool left_shift,Atom **args,uint32_t n) {
    if (n!=2 || !is_exact_int_atom(args[0]) || !is_exact_int_atom(args[1]))
        return bitwise_refused(a,"expected-integers");
    /* Fast path for small int64 value + small int64 shift count. */
    if (args[0]->ground.gkind==GV_INT && args[1]->ground.gkind==GV_INT) {
        int64_t x=args[0]->ground.ival,s=args[1]->ground.ival;
        if (s<0) return bitwise_refused(a,"negative-shift");
        if (s==0 || x==0) return atom_int(a,x);
        if (!left_shift) {
            if (s>=63) return atom_int(a,x<0 ? -1 : 0);
            int64_t r=x>=0 ? (x >> s) : ~((~x) >> s);
            return atom_int(a,r);
        }
        if (s<63) {
            uint64_t limit=(uint64_t)INT64_MAX >> (unsigned)s;
            uint64_t check=x>=0 ? (uint64_t)x : (uint64_t)(-(x+1));
            if (check<=limit) return atom_int(a,(int64_t)((uint64_t)x << (unsigned)s));
        }
    }
#if CETTA_BUILD_WITH_GMP
    mpz_t val,sh,out;mpz_inits(val,sh,out,NULL);
    Atom *result;
    if (!exact_integer(args[0],val) || !exact_integer(args[1],sh))
        result=bitwise_refused(a,"expected-integers");
    else if (mpz_sgn(sh)<0)
        result=bitwise_refused(a,"negative-shift");
    else if (mpz_sgn(val)==0 || mpz_sgn(sh)==0)
        result=atom_bigint_from_mpz(a,val);
    else if (!left_shift) {
        size_t bits=mpz_sizeinbase(val,2);
        if (!mpz_fits_ulong_p(sh) || mpz_get_ui(sh)>=bits+1u)
            result=atom_int(a,mpz_sgn(val)<0 ? -1 : 0);
        else {
            mpz_fdiv_q_2exp(out,val,(mp_bitcnt_t)mpz_get_ui(sh));
            result=atom_bigint_from_mpz(a,out);
        }
    } else {
        size_t bits=mpz_sizeinbase(val,2);
        if (!mpz_fits_ulong_p(sh))
            result=bitwise_refused(a,"shift-too-large");
        else {
            unsigned long s=mpz_get_ui(sh);
            if ((uint64_t)s>CETTA_MATH_MAX_SHIFT_BITS ||
                (uint64_t)bits+(uint64_t)s>CETTA_MATH_MAX_SHIFT_BITS)
                result=bitwise_refused(a,"shift-too-large");
            else {
                mpz_mul_2exp(out,val,(mp_bitcnt_t)s);
                result=atom_bigint_from_mpz(a,out);
            }
        }
    }
    mpz_clears(val,sh,out,NULL);
    return result;
#else
    CettaDecInt val,sh,out;
    cetta_decint_init(&val);cetta_decint_init(&sh);cetta_decint_init(&out);
    Atom *result;
    if (!exact_decint(args[0],&val) || !exact_decint(args[1],&sh))
        result=bitwise_refused(a,"expected-integers");
    else if (cetta_decint_sign(&sh)<0)
        result=bitwise_refused(a,"negative-shift");
    else if (cetta_decint_sign(&val)==0 || cetta_decint_sign(&sh)==0)
        result=atom_from_decint(a,&val);
    else if (!left_shift) {
        int64_t s=0;
        uint64_t bits=cetta_decint_bit_length(&val);
        if (!cetta_decint_fits_i64(&sh,&s) || (uint64_t)s>=bits+1u)
            result=atom_int(a,cetta_decint_sign(&val)<0 ? -1 : 0);
        else if (!cetta_decint_fdiv_2exp(&out,&val,(uint64_t)s))
            result=bitwise_refused(a,"out-of-memory");
        else
            result=atom_from_decint(a,&out);
    } else {
        int64_t s=0;
        uint64_t bits=cetta_decint_bit_length(&val);
        if (!cetta_decint_fits_i64(&sh,&s) || (uint64_t)s>CETTA_MATH_MAX_SHIFT_BITS ||
            bits+(uint64_t)s>CETTA_MATH_MAX_SHIFT_BITS)
            result=bitwise_refused(a,"shift-too-large");
        else if (!cetta_decint_mul_2exp(&out,&val,(uint64_t)s))
            result=bitwise_refused(a,"out-of-memory");
        else
            result=atom_from_decint(a,&out);
    }
    cetta_decint_free(&val);cetta_decint_free(&sh);cetta_decint_free(&out);
    return result;
#endif
}

Atom *cetta_math_dispatch(Arena *a, Atom *head, Atom **args, uint32_t n) {
    if (atom_is_symbol(head,"__cetta_lib_math_integer_divmod")) return integer_divmod(a,args,n);
    if (atom_is_symbol(head,"__cetta_lib_math_bit_and")) return bitwise_binary(a,MATH_BIT_AND,args,n);
    if (atom_is_symbol(head,"__cetta_lib_math_bit_or")) return bitwise_binary(a,MATH_BIT_OR,args,n);
    if (atom_is_symbol(head,"__cetta_lib_math_bit_xor")) return bitwise_binary(a,MATH_BIT_XOR,args,n);
    if (atom_is_symbol(head,"__cetta_lib_math_bit_not")) return bitwise_not(a,args,n);
    if (atom_is_symbol(head,"__cetta_lib_math_bit_lshift")) return bitwise_shift(a,true,args,n);
    if (atom_is_symbol(head,"__cetta_lib_math_bit_rshift")) return bitwise_shift(a,false,args,n);
    if (!atom_is_symbol(head,"__cetta_lib_math_binary64_parts")) return NULL;
    if (n!=1 || !args[0] || args[0]->kind!=ATOM_GROUNDED || args[0]->ground.gkind!=GV_FLOAT)
        return atom_expr2(a,atom_symbol(a,"Binary64RefusedV1"),atom_symbol(a,"expected-float"));
    uint64_t bits;
    memcpy(&bits,&args[0]->ground.fval,sizeof(bits));
    int sign=(bits>>63) ? -1 : 1;
    uint64_t fraction=bits&UINT64_C(0x000fffffffffffff);
    unsigned exponent=(unsigned)((bits>>52)&2047u);
    if (exponent==2047u) {
        if (!fraction) return atom_expr2(a,atom_symbol(a,"Binary64InfinityV1"),atom_int(a,sign));
        return atom_expr3(a,atom_symbol(a,"Binary64NaNV1"),atom_int(a,sign),atom_int(a,(int64_t)fraction));
    }
    int power=exponent ? (int)exponent-1075 : -1074;
    uint64_t mantissa=exponent ? fraction+(UINT64_C(1)<<52) : fraction;
    Atom *fields[]={atom_symbol(a,"Binary64PartsV1"),atom_int(a,sign),
                   atom_int(a,(int64_t)mantissa),atom_int(a,power)};
    return atom_expr(a,fields,4);
}
