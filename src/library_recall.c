#include "library_recall.h"
#include "atom_wire.h"
#include "eval.h"
#include "grounded.h"
#include "recall_index.h"
#include "tensor_dense_v1.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char kind[] = "recall-index-v1";
typedef struct {
    Atom *record;
    unsigned char *key;
    size_t key_length;
    const char *invalid;
} Record;
typedef struct {
    Arena owner;
    Atom *profile;
    size_t width, count, used;
    CettaRecallIndex *index;
    Record *rows;
    double *zero;
    bool invalid, poisoned;
} Records;

static bool tag(Atom *a, const char *name, size_t n) {
    return a && a->kind == ATOM_EXPR && a->expr.len == n && atom_is_symbol(a->expr.elems[0],name);
}
static bool natural(Atom *a, size_t *v) {
    if (!a || a->kind != ATOM_GROUNDED || a->ground.gkind != GV_INT || a->ground.ival < 0 ||
        (uint64_t)a->ground.ival > SIZE_MAX) return false;
    *v = (size_t)a->ground.ival; return true;
}
static const double *vector(Atom *a, size_t width) {
    if (!a || a->kind != ATOM_GROUNDED || a->ground.gkind != GV_TENSOR) return NULL;
    CettaDenseTensorV1 *v = a->ground.ptr;
    if (cetta_dense_tensor_v1_dtype(v) != CETTA_DENSE_TENSOR_V1_F64 ||
        cetta_dense_tensor_v1_rank(v) != 1 || cetta_dense_tensor_v1_count(v) != width) return NULL;
    return cetta_dense_tensor_v1_data(v);
}
static Atom *fault(Arena *a, Atom *id, const char *reason) {
    return atom_expr(a,(Atom *[]){atom_symbol(a,"MemoryFailure"),
        id ? atom_deep_copy(a,id) : atom_symbol(a,"query"),atom_symbol(a,reason)},3);
}
static void release(void *raw) {
    Records *s = raw;
    if (!s) return;
    if (s->rows) for (size_t i=0;i<s->used;i++) free(s->rows[i].key);
    free(s->rows); free(s->zero); cetta_recall_free(s->index); arena_free(&s->owner); free(s);
}
static Records *open_rows(Atom *profile, size_t width, size_t count) {
    if (count > SIZE_MAX/sizeof(Record) || width > SIZE_MAX/sizeof(double)) return NULL;
    Records *s = calloc(1,sizeof(*s));
    if (!s) return NULL;
    arena_init_detached(&s->owner);
    s->width=width; s->count=count; s->index=cetta_recall_create(count,width);
    s->rows=count ? calloc(count,sizeof(*s->rows)) : NULL;
    s->zero=calloc(width,sizeof(double)); s->profile=atom_deep_copy(&s->owner,profile);
    if (!s->index || (count && !s->rows) || !s->zero || !s->profile) { release(s); return NULL; }
    return s;
}
static void storage(const void *raw, CettaStorageCensus *census) {
    const Records *s=raw;
    if (!s || !cetta_storage_object(census,s,sizeof(*s),CETTA_STORAGE_BLOCK)) return;
    cetta_storage_array(census,s->rows,s->count,sizeof(Record),0);
    cetta_storage_array(census,s->zero,s->width,sizeof(double),0);
    cetta_storage_object(census,s->index,cetta_recall_retained(s->index),CETTA_STORAGE_BLOCK);
    for (size_t i=0;i<s->used;i++) cetta_storage_array(census,s->rows[i].key,s->rows[i].key_length,1,0);
    arena_storage_census(&s->owner,census);
}
static bool append(Records *s, Atom *row) {
    if (s->used == s->count || !tag(row,"Memory",7)) return false;
    Record *r=&s->rows[s->used];
    r->record=atom_deep_copy(&s->owner,row);
    if (!r->record) return false;
    Atom **v=r->record->expr.elems;
    if (cetta_atom_wire_encode(v[1],&r->key,&r->key_length) != ATOM_WIRE_OK) return false;
    const double *data=vector(v[4],s->width);
    if (!atom_eq(v[3],s->profile)) r->invalid="profile-or-dtype";
    else if (!data) r->invalid="dimensions";
    else if (!cetta_recall_append(s->index,data)) r->invalid="nonfinite-vector";
    if (r->invalid) {
        s->invalid=true;
        if (!cetta_recall_append(s->index,s->zero)) { free(r->key); return false; }
    }
    s->used++; return true;
}
static bool word(Atom *a, const char *text) {
    return a && a->kind==ATOM_GROUNDED && a->ground.gkind==GV_STRING &&
        atom_string_len(a)==strlen(text) && memcmp(a->ground.sval,text,strlen(text))==0;
}
static bool matches(Atom *filter, Atom *meta) {
    if (atom_is_symbol(filter,"All")) return true;
    if (tag(filter,"Not",2)) return !matches(filter->expr.elems[1],meta);
    bool conjunction=tag(filter,"And",2);
    if (conjunction || tag(filter,"Or",2)) {
        Atom *parts=filter->expr.elems[1];
        for (size_t i=0;i<parts->expr.len;i++)
            if (matches(parts->expr.elems[i],meta)!=conjunction) return !conjunction;
        return conjunction;
    }
    bool by_kind=tag(filter,"Kind",2), exists=tag(filter,"Exists",2), present=false;
    Atom *key=filter->expr.elems[1];
    if (meta->kind==ATOM_EXPR) for (size_t i=0;i<meta->expr.len;i++) {
        Atom *pair=meta->expr.elems[i];
        if (pair->kind!=ATOM_EXPR || pair->expr.len!=2) continue;
        if (by_kind ? !word(pair->expr.elems[0],"type") : !atom_eq(pair->expr.elems[0],key)) continue;
        present=true;
        if (exists || atom_eq(pair->expr.elems[1],by_kind ? key : filter->expr.elems[2])) return true;
    }
    return by_kind && !present && word(key,"memory");
}
static bool valid_filter(Atom *f) {
    if (atom_is_symbol(f,"All") || tag(f,"Eq",3) || tag(f,"Exists",2) || tag(f,"Kind",2)) return true;
    if (tag(f,"Not",2)) return valid_filter(f->expr.elems[1]);
    if (!tag(f,"And",2) && !tag(f,"Or",2)) return false;
    Atom *list=f->expr.elems[1];
    if (list->kind!=ATOM_EXPR) return false;
    for (size_t i=0;i<list->expr.len;i++) if (!valid_filter(list->expr.elems[i])) return false;
    return true;
}
typedef struct ScoreKey {
    Arena arena;
    ArenaMark empty;
    Atom *value;
    struct ScoreKey *next;
} ScoreKey;
typedef struct {
    Records *s;
    Atom *filter, *scorer, *query, *error;
    Space *space;
    Arena *output;
    Arena callback;
    ScoreKey *unused;
    size_t bad;
} Scan;
static bool eligible(void *context,size_t i) {
    Scan *scan=context;
    Record *r=&scan->s->rows[i];
    if (!matches(scan->filter,r->record->expr.elems[6])) return false;
    if (r->invalid && scan->bad==SIZE_MAX) scan->bad=i;
    return true;
}
static int compare_ids(void *context,size_t i,size_t j) {
    const Record *rows=((Scan *)context)->s->rows, *a=&rows[i], *b=&rows[j];
    size_t n=a->key_length < b->key_length ? a->key_length : b->key_length;
    int order=memcmp(a->key,b->key,n);
    if (order) return order;
    return (a->key_length>b->key_length)-(a->key_length<b->key_length);
}
static int compare_keys(const void *left, const void *right) {
    const ScoreKey *a=left,*b=right;
    int order=0;
    /* Each score was admitted by the same numeric order at insertion. */
    (void)grounded_compare_numeric_atoms(a->value,b->value,&order);
    return order;
}
static void recycle_key(void *ctx,void *raw) {
    Scan *s=ctx; ScoreKey *key=raw;
    arena_reset(&key->arena,key->empty);
    key->next=s->unused; s->unused=key;
}
static void release_keys(Scan *s) {
    while (s->unused) {
        ScoreKey *key=s->unused; s->unused=key->next;
        arena_free(&key->arena); free(key);
    }
}
static bool custom_score(void *context,size_t i,CettaRecallHit *hit) {
    Scan *s=context;
    if (s->bad!=SIZE_MAX || eval_native_interrupted()) return false;
    Arena *a=&s->callback;
    ArenaMark mark=arena_mark(a);
    Atom **values=NULL,*error=NULL;
    size_t count=0;
    Atom *call=atom_expr(a,(Atom *[]){s->scorer,s->query,s->s->rows[i].record},3);
    bool ok=eval_interaction_values(s->space,a,call,&values,&count,&error);
    if (error) s->error=atom_deep_copy(s->output,error);
    if (ok && count==1 && atom_is_error(values[0])) s->error=atom_deep_copy(s->output,values[0]);
    int order;
    ok=ok && count==1 && grounded_compare_numeric_atoms(values[0],values[0],&order) &&
       !(values[0]->kind==ATOM_GROUNDED && values[0]->ground.gkind==GV_FLOAT && !isfinite(values[0]->ground.fval));
    if (ok) {
        ScoreKey *key=s->unused;
        if (key) s->unused=key->next;
        else {
            key=malloc(sizeof(*key));
            if (key) { arena_init_detached(&key->arena); key->empty=arena_mark(&key->arena); }
        }
        if (!key) ok=false;
        else {
            hit->key=key;
            key->value=atom_deep_copy(&key->arena,values[0]);
            ok=key->value!=NULL;
        }
    }
    free(values); arena_reset(a,mark); return ok;
}
static Atom *search(Arena *a,Space *space,Records *s,Atom *query,Atom *karg,Atom *filter,Atom *selector) {
    if (s->used!=s->count || s->poisoned) return fault(a,NULL,"incomplete-index");
    if (!valid_filter(filter)) return fault(a,NULL,"invalid-filter");
    Scan scan={.s=s,.filter=filter,.space=space,.output=a,.query=query,.bad=SIZE_MAX};
    if (atom_is_symbol(selector,"eligible")) {
        Atom **rows=s->count ? malloc(s->count*sizeof(*rows)) : NULL;
        if (s->count && !rows) return fault(a,NULL,"allocation-failure");
        CettaExprLen n=0;
        for (size_t i=0;i<s->count;i++) if (eligible(&scan,i)) rows[n++]=atom_deep_copy(a,s->rows[i].record);
        Atom *result=atom_expr(a,rows,n); free(rows);
        if (scan.bad!=SIZE_MAX) return fault(a,s->rows[scan.bad].record->expr.elems[1],s->rows[scan.bad].invalid);
        return result;
    }
    bool reference=tag(selector,"Reference",2);
    if (reference) selector=selector->expr.elems[1];
    size_t k;
    if (!natural(karg,&k)) return fault(a,NULL,"invalid-count");
    size_t cap=k<s->count ? k : s->count;
    CettaRecallHit *hits=cap ? malloc(cap*sizeof(*hits)) : NULL;
    if (cap && !hits) return fault(a,NULL,"allocation-failure");
    CettaRecallView view={.context=&scan,.eligible=(!s->invalid && atom_is_symbol(filter,"All")) ? NULL : eligible,.tie=compare_ids};
    CettaRecallStats stats;
    size_t count=0,bad=SIZE_MAX; const char *failure=NULL;
    if (tag(selector,"RankBy",2)) {
        scan.scorer=selector->expr.elems[1];
        view.compare_keys=compare_keys; view.drop_key=recycle_key;
        arena_init_detached(&scan.callback);
        failure=cetta_recall_rank(s->count,view,custom_score,k,hits,&count,&bad,&stats);
        arena_free(&scan.callback);
    } else {
        const double *q=vector(query,s->width);
        bool cosine=atom_is_symbol(selector,"memory:nearest-cosine");
        if (!cosine && !atom_is_symbol(selector,"memory:nearest-l2")) failure="unknown-metric";
        else if (!q) failure="dimensions";
        else failure=cetta_recall_nearest(s->index,view,cosine ? RECALL_COSINE : RECALL_SQUARED_L2,
                                          q,k,reference,hits,&count,&bad,&stats);
    }
    if (scan.bad!=SIZE_MAX) { bad=scan.bad; failure=s->rows[bad].invalid; }
    if (failure) {
        for (size_t i=0;i<count;i++) if (hits[i].key) recycle_key(&scan,hits[i].key);
        release_keys(&scan); free(hits); return scan.error ? scan.error : fault(a,bad==SIZE_MAX ? NULL : s->rows[bad].record->expr.elems[1],failure);
    }
    Atom **items=count ? malloc(count*sizeof(*items)) : NULL;
    if (count && !items) {
        for (size_t i=0;i<count;i++) if (hits[i].key) recycle_key(&scan,hits[i].key);
        release_keys(&scan); free(hits); return fault(a,NULL,"allocation-failure");
    }
    for (size_t i=0;i<count;i++) {
        Atom **row=s->rows[hits[i].row].record->expr.elems;
        Atom *info=atom_expr(a,(Atom *[]){atom_symbol(a,"MemoryInfo"),atom_deep_copy(a,row[1]),
            atom_deep_copy(a,row[2]),atom_deep_copy(a,row[5]),atom_deep_copy(a,row[6])},5);
        ScoreKey *key=hits[i].key;
        Atom *score=key ? atom_deep_copy(a,key->value) : atom_float(a,hits[i].distance);
        items[i]=atom_expr2(a,score,info);
        if (key) recycle_key(&scan,key);
    }
    Atom *result=atom_expr(a,items,(CettaExprLen)count);
    release_keys(&scan); free(items); free(hits);
    Atom *counters=atom_expr(a,(Atom *[]){atom_symbol(a,"RecallStats"),atom_int(a,stats.examined),
        atom_int(a,stats.eligible),atom_int(a,stats.reranked),atom_int(a,stats.code_bytes),
        atom_int(a,stats.certificate_bytes),atom_int(a,stats.exact_bytes),atom_int(a,stats.heap_peak)},8);
    return atom_expr3(a,atom_symbol(a,"RecallAnswer"),result,counters);
}

Atom *cetta_recall_dispatch(CettaLibraryContext *ctx,Space *space,Arena *a,Atom **args,uint32_t n) {
    if (!n) return fault(a,NULL,"invalid-command");
    bool from_space=atom_is_symbol(args[0],"from-space");
    if ((from_space || atom_is_symbol(args[0],"new")) && n==4) {
        size_t width,count;
        Space *source=NULL;
        if (!natural(args[2],&width) || !width) return fault(a,NULL,"dimensions");
        if (from_space) {
            if (args[3]->kind!=ATOM_GROUNDED || args[3]->ground.gkind!=GV_SPACE) return fault(a,NULL,"invalid-space");
            source=args[3]->ground.ptr; count=space_length64(source);
        } else if (!natural(args[3],&count)) return fault(a,NULL,"invalid-count");
        if (count>UINT32_MAX) return fault(a,NULL,"capacity");
        Records *s=open_rows(args[1],width,count);
        if (!s) return fault(a,NULL,"allocation-failure");
        if (from_space) {
            SpaceOccurrenceCursor cursor;
            space_occurrence_cursor_init_empty(&cursor);
            bool ready = space_occurrence_cursor_init_scan(source, &cursor);
            SpaceOccurrenceCursorStep step = SPACE_OCCURRENCE_CURSOR_END;
            CettaIndex at;
            while (ready && (step=space_occurrence_cursor_next(&cursor,&at,NULL))==SPACE_OCCURRENCE_CURSOR_ITEM)
                ready=append(s,space_occurrence_cursor_atom(&cursor,at));
            space_occurrence_cursor_release(&cursor);
            if (!ready || step!=SPACE_OCCURRENCE_CURSOR_END || s->used!=count) {
                release(s); return fault(a,NULL,"incomplete-source");
            }
        }
        uint64_t id;
        if (!cetta_native_handle_alloc(ctx,kind,s,release,&id)) { release(s); return fault(a,NULL,"allocation-failure"); }
        if (!cetta_native_handle_set_storage(ctx,kind,id,storage)) {
            cetta_native_handle_close(ctx,kind,id); return fault(a,NULL,"allocation-failure");
        }
        Atom *h=cetta_native_handle_owned_atom(ctx,a,kind,id);
        if (!h) { cetta_native_handle_close(ctx,kind,id); return fault(a,NULL,"allocation-failure"); }
        return h;
    }
    if (n<2) return fault(a,NULL,"invalid-command");
    bool add=atom_is_symbol(args[0],"append");
    CettaNativeHandleUse use={0};
    if (!cetta_native_handle_acquire_owned(ctx,kind,args[1],
            add ? CETTA_NATIVE_HANDLE_USE_EXCLUSIVE : CETTA_NATIVE_HANDLE_USE_LIFETIME,&use))
        return fault(a,NULL,"closed-or-busy-index");
    Records *s=cetta_native_handle_use_resource(&use);
    Atom *result;
    if (add && n==3 && args[2]->kind==ATOM_EXPR && !s->poisoned) {
        for (size_t i=0;i<args[2]->expr.len;i++) if (!append(s,args[2]->expr.elems[i])) { s->poisoned=true; break; }
        result=s->poisoned ? fault(a,NULL,"invalid-record") : atom_int(a,s->used);
    } else if (atom_is_symbol(args[0],"query") && n==6) result=search(a,space,s,args[2],args[3],args[4],args[5]);
    else result=fault(a,NULL,"invalid-command");
    cetta_native_handle_use_release(&use);
    return result;
}
