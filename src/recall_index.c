#include "recall_index.h"
#include "int8_screen_kernel.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize ("fp-contract=off")
#endif

/* The normalized direction is evaluated using the public raw cosine query's
 * schedule, including its initial division by peak. Keep the wide vectors
 * with their owner. Only surviving rows are revisited. */
typedef struct { double scale, error, length; } Certificate;
typedef struct { const double *raw; double peak, inverse; } ExactRow;
struct CettaRecallIndex {
    size_t capacity, used, width;
    bool compact;
    int8_t *codes;
    Certificate *cert;
    ExactRow *exact;
    double *scratch;
};

static bool direction(const double *x, size_t width, double *u, ExactRow *r, double *length) {
    double peak = 0, sum = 0;
    for (size_t j = 0; j < width; ++j) {
        if (!isfinite(x[j])) return false;
        if (fabs(x[j]) > peak) peak = fabs(x[j]);
    }
    *r = (ExactRow){.raw = x, .peak = peak};
    if (!peak) {
        memset(u, 0, width * sizeof(*u)); *length = 0;
        return true;
    }
    for (size_t j = 0; j < width; ++j) {
        u[j] = x[j] / peak;
        sum += u[j] * u[j];
    }
    double norm = sqrt(sum);
    r->inverse = 1. / norm;
    *length = peak * norm;
    for (size_t j = 0; j < width; ++j) u[j] *= r->inverse;
    return true;
}

CettaRecallIndex *cetta_recall_create(size_t n, size_t d) {
    if (!d || d > SIZE_MAX / sizeof(double) || n > SIZE_MAX / d ||
        n > SIZE_MAX / sizeof(Certificate) || n > SIZE_MAX / sizeof(ExactRow)) return NULL;
    CettaRecallIndex *ix = calloc(1, sizeof(*ix));
    if (!ix) return NULL;
    ix->capacity = n; ix->width = d;
    ix->compact = cetta_int8_screen_admitted(d);
    ix->exact = n ? malloc(n * sizeof(*ix->exact)) : NULL;
    ix->cert = n ? malloc(n * sizeof(*ix->cert)) : NULL;
    ix->codes = n && ix->compact ? malloc(n*d) : NULL;
    ix->scratch = malloc(d * sizeof(double));
    if (!ix->scratch || (n && (!ix->exact || !ix->cert || (ix->compact && !ix->codes)))) {
        cetta_recall_free(ix); return NULL;
    }
    return ix;
}

void cetta_recall_free(CettaRecallIndex *ix) {
    if (ix) { free(ix->codes); free(ix->cert); free(ix->exact); free(ix->scratch); free(ix); }
}

size_t cetta_recall_retained(const CettaRecallIndex *ix) {
    return sizeof(*ix) + ix->width*sizeof(double) +
        ix->capacity * (sizeof(Certificate) + sizeof(ExactRow) + (ix->codes ? ix->width : 0));
}

bool cetta_recall_append(CettaRecallIndex *ix, const double *raw) {
    if (!raw || ix->used >= ix->capacity) return false;
    size_t i = ix->used, d = ix->width;
    Certificate *c = &ix->cert[i];
    *c = (Certificate){0};
    if (!direction(raw, d, ix->scratch, &ix->exact[i], &c->length)) return false;
    if (ix->compact && !cetta_int8_screen_admitted(d)) ix->compact = false;
    double copy_norm, norm;
    if (ix->compact) {
        if (!cetta_int8_quantize(ix->scratch, d, ix->codes+i*d,
                                &c->scale, &c->error, &copy_norm, &norm)) return false;
        c->error = fmax(c->error, nextafter(copy_norm - 1., INFINITY));
    }
    ix->used++;
    return true;
}

static bool better(CettaRecallView view, CettaRecallHit a, CettaRecallHit b) {
    if (view.compare_keys) {
        int cmp=view.compare_keys(a.key,b.key);
        if (cmp) return cmp<0;
    } else if (a.distance != b.distance) return a.distance < b.distance;
    return view.tie ? view.tie(view.context, a.row, b.row) < 0 : a.row < b.row;
}

static void sift(CettaRecallHit *heap, size_t n, size_t root, CettaRecallView view, CettaRecallHit value) {
    while (root < n/2) {
        size_t child = root*2+1;
        if (child+1 < n && better(view, heap[child], heap[child+1])) child++;
        if (!better(view, value, heap[child])) break;
        heap[root] = heap[child]; root = child;
    }
    heap[root] = value;
}

static void *offer(CettaRecallHit *heap, size_t *n, size_t k, CettaRecallView view, CettaRecallHit value) {
    if (!k) return value.key;
    if (*n == k) {
        if (!better(view, value, heap[0])) return value.key;
        void *retired=heap[0].key;
        sift(heap, *n, 0, view, value);
        return retired;
    }
    size_t child = (*n)++;
    while (child) {
        size_t parent = (child-1)/2;
        if (!better(view, heap[parent], value)) break;
        heap[child] = heap[parent]; child = parent;
    }
    heap[child] = value;
    return NULL;
}

static void finish(CettaRecallHit *heap, size_t n, CettaRecallView view) {
    while (n > 1) {
        CettaRecallHit root = heap[0], last = heap[--n];
        sift(heap, n, 0, view, last); heap[n] = root;
    }
}

const char *cetta_recall_rank(size_t rows, CettaRecallView view, CettaRecallScore score,
    size_t k, CettaRecallHit *hits, size_t *count, size_t *bad_row, CettaRecallStats *stats) {
    *count = 0; *bad_row = SIZE_MAX; *stats = (CettaRecallStats){0};
    size_t kept = 0;
    for (size_t i = 0; i < rows; ++i) {
        stats->examined++;
        if (view.eligible && !view.eligible(view.context, i)) continue;
        stats->eligible++;
        CettaRecallHit item={.row=i};
        if (!score(view.context, i, &item) || (!view.compare_keys && !isfinite(item.distance))) {
            if (view.drop_key) {
                if (item.key) view.drop_key(view.context,item.key);
                for (size_t j=0;j<kept;j++) view.drop_key(view.context,hits[j].key);
            }
            *bad_row = i; return "invalid-score";
        }
        stats->reranked++;
        void *retired=offer(hits,&kept,k,view,item);
        if (retired && view.drop_key) view.drop_key(view.context,retired);
    }
    finish(hits, kept, view); *count = kept; stats->heap_peak = kept;
    return NULL;
}

static double exact_distance(CettaRecallMetric metric, ExactRow row, const double *query,
    const double *unit_query, size_t d) {
    double sum = 0;
    if (metric == RECALL_SQUARED_L2) {
        for (size_t j = 0; j < d; ++j) { double diff = row.raw[j]-query[j]; sum += diff*diff; }
        return sum;
    }
    for (size_t j = 0; j < d; ++j) sum += ((row.raw[j]/row.peak)*row.inverse)*unit_query[j];
    return 1. - fmax(-1., fmin(1., sum));
}

/* Radius for the dot of the computed unit vectors. Both are of norm at most
 * 2. Cauchy-Schwarz uses the measured norms; the last term covers arithmetic
 * on unit vectors, scale products, and the final endpoints. For squared L2
 * the two rounded lengths and normalization schedules contribute O(d*eps)
 * times (|x|+|q|)^2; this also dominates squared-difference accumulation.
 * Outside the safe exponent range, use the direct reference for that row. */
static void distance_bounds(CettaRecallMetric metric, const Certificate *x, const Certificate *q,
    int32_t dot, double query_factor, double slack, double *lower, double *upper) {
    double center = (x->scale*q->scale)*(double)dot;
    /* The stored error dominates both the row residual and copy_norm - 1.
     * Thus err_x * norm_q + norm_copy_x * err_q <= err_x * (norm_q + err_q) + err_q. */
    double error = x->error * query_factor + q->error + slack;
    if (metric == RECALL_COSINE) {
        *lower = 1.-center-error; *upper = 1.-center+error;
        if (*lower < 0) *lower = 0;
        if (*upper > 2) *upper = 2;
        return;
    }
    double r = x->length, s = q->length;
    if (r > 1e150 || s > 1e150 || (r && r < 1e-140) || (s && s < 1e-140)) {
        *lower = -INFINITY; *upper = INFINITY; return;
    }
    double z = r*r + s*s - (2*r*s)*center;
    double radius = (2*r*s)*error + slack*(r+s)*(r+s) + DBL_MIN;
    *lower = fmax(0., z-radius); *upper = z+radius;
}

const char *cetta_recall_nearest(const CettaRecallIndex *ix, CettaRecallView view,
    CettaRecallMetric metric, const double *query, size_t k, bool reference,
    CettaRecallHit *hits, size_t *count, size_t *bad_row, CettaRecallStats *stats) {
    *count = 0; *bad_row = SIZE_MAX; *stats = (CettaRecallStats){0};
    size_t n = ix->used, d = ix->width, kept = 0;
    bool screened = !reference && k && n && ix->compact && cetta_int8_screen_admitted(d);
    double *unit = malloc(d*sizeof(double));
    int8_t *codes = screened ? malloc(d) : NULL;
    double *bounds = screened ? malloc(n*sizeof(double)) : NULL;
    const char *failure = NULL;
    ExactRow qrow;
    Certificate q = {0};
    if (!unit || (screened && (!codes || !bounds))) { failure="allocation-failure"; goto done; }
    if (!direction(query,d,unit,&qrow,&q.length)) { failure="nonfinite-vector"; goto done; }
    if (metric == RECALL_COSINE && !qrow.peak) { failure="zero-norm"; goto done; }
    uint32_t correction = 0;
    CettaInt8Dot dot = NULL;
    double query_factor = 0;
    if (screened) {
        double copy_norm, norm;
        if (!cetta_int8_quantize(unit,d,codes,&q.scale,&q.error,&copy_norm,&norm)) {
            failure="nonfinite-vector"; goto done;
        }
        query_factor = nextafter(norm + q.error, INFINITY);
        dot = cetta_int8_prepare_dot(codes,d,&correction);
    }
    double slack = (64.*(double)d+128.)*DBL_EPSILON;
    for (size_t i = 0; i < n; ++i) {
        stats->examined++;
        if (view.eligible && !view.eligible(view.context,i)) {
            if (screened) bounds[i] = NAN;
            continue;
        }
        stats->eligible++;
        const Certificate *row = &ix->cert[i];
        if (metric == RECALL_COSINE && !row->length) { *bad_row=i; failure="zero-norm"; goto done; }
        if (screened) {
            double hi;
            int32_t product = dot(ix->codes+i*d, codes, d, correction);
            distance_bounds(metric,row,&q,product,query_factor,slack,&bounds[i],&hi);
            stats->code_bytes += d; stats->certificate_bytes += sizeof(*row);
            /* Equal upper endpoints are interchangeable as witnesses. */
            if (kept < k || hi < hits[0].distance)
                offer(hits,&kept,k,(CettaRecallView){0},(CettaRecallHit){.row=i,.distance=hi});
        }
    }
    /* Exact witness distances tighten the kth upper bound. Each witness is
     * removed from the second pass only after its exact value is retained. */
    if (screened && kept) {
        for (size_t j=0;j<kept;j++) {
            size_t i=hits[j].row;
            double value=exact_distance(metric,ix->exact[i],query,unit,d);
            stats->reranked++; stats->exact_bytes+=d*sizeof(double);
            if (!isfinite(value)) { *bad_row=i; failure="nonfinite-distance"; goto done; }
            hits[j].distance=value;
            bounds[i]=NAN;
        }
        /* Heapify the k rescored witnesses in place. */
        for (size_t j=kept/2;j>0;j--) sift(hits,kept,j-1,view,hits[j-1]);
    }
    for (size_t i = 0; i < n; ++i) {
        if (screened ? (!kept || !(bounds[i] <= hits[0].distance))
                     : (view.eligible && !view.eligible(view.context,i))) continue;
        double value = exact_distance(metric,ix->exact[i],query,unit,d);
        stats->reranked++; stats->exact_bytes += d*sizeof(double);
        if (!isfinite(value)) { *bad_row=i; failure="nonfinite-distance"; goto done; }
        offer(hits,&kept,k,view,(CettaRecallHit){.row=i,.distance=value});
    }
    finish(hits,kept,view); *count = kept; stats->heap_peak = kept;
done:
    free(bounds); free(codes); free(unit);
    return failure;
}
