/**
 * @file    calc_matrix.c
 * @brief   Matrix arithmetic for the maths engine (guidebook chapter 6).
 */

#include "calc_engine_internal.h"
#include <math.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * Stage 2c — Matrix math helpers
 *--------------------------------------------------------------------------*/

/** Determinant for any square matrix (1×1 through 6×6) via Gaussian elimination. */
double CalcMatrix_Det(const CalcMatrix_t *m)
{
    int    n = m->rows;
    double a[CALC_MATRIX_MAX_DIM][CALC_MATRIX_MAX_DIM];
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            a[i][j] = m->data[i][j];

    double det = 1.0;
    for (int col = 0; col < n; col++) {
        /* Partial pivoting */
        int    pivot   = col;
        double max_val = fabs(a[col][col]);
        for (int row = col + 1; row < n; row++) {
            if (fabs(a[row][col]) > max_val) {
                max_val = fabs(a[row][col]);
                pivot   = row;
            }
        }
        if (max_val < CALC_SINGULARITY_EPS) return 0.0; /* singular */
        if (pivot != col) {
            for (int j = 0; j < n; j++) {
                double tmp  = a[col][j];
                a[col][j]   = a[pivot][j];
                a[pivot][j] = tmp;
            }
            det = -det;
        }
        det *= a[col][col];
        for (int row = col + 1; row < n; row++) {
            double factor = a[row][col] / a[col][col];
            for (int j = col; j < n; j++)
                a[row][j] -= factor * a[col][j];
        }
    }
    return det;
}

/** Transpose src into dst (dst may be the ANS slot, src must differ). */
void CalcMatrix_Transpose(const CalcMatrix_t *src, CalcMatrix_t *dst)
{
    dst->rows = src->cols;
    dst->cols = src->rows;
    for (int r = 0; r < src->rows; r++)
        for (int c = 0; c < src->cols; c++)
            dst->data[c][r] = src->data[r][c];
}

/** Copy src to dst then swap rows r1 and r2 (0-based). */
void CalcMatrix_RowSwap(const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++) {
        double tmp       = dst->data[r1][c];
        dst->data[r1][c] = dst->data[r2][c];
        dst->data[r2][c] = tmp;
    }
}

/** Copy src to dst then add row[r2] into row[r1] (0-based). */
void CalcMatrix_RowPlus(const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++)
        dst->data[r1][c] += dst->data[r2][c];
}

/** Copy src to dst then multiply row[r] by scalar k (0-based). */
void CalcMatrix_MRow(double k, const CalcMatrix_t *src, int r, CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++)
        dst->data[r][c] *= k;
}

/** Copy src to dst then add k*row[r2] into row[r1] (0-based). */
void CalcMatrix_MRowPlus(double k, const CalcMatrix_t *src, int r1, int r2,
                         CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++)
        dst->data[r1][c] += k * src->data[r2][c];
}

/** Element-wise add: A + B → dst.  Requires identical dimensions. */
bool CalcMatrix_Add(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst)
{
    if (a->rows != b->rows || a->cols != b->cols) return false;
    dst->rows = a->rows;
    dst->cols = a->cols;
    for (int r = 0; r < a->rows; r++)
        for (int c = 0; c < a->cols; c++)
            dst->data[r][c] = a->data[r][c] + b->data[r][c];
    return true;
}

/** Element-wise subtract: A - B → dst.  Requires identical dimensions. */
bool CalcMatrix_Sub(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst)
{
    if (a->rows != b->rows || a->cols != b->cols) return false;
    dst->rows = a->rows;
    dst->cols = a->cols;
    for (int r = 0; r < a->rows; r++)
        for (int c = 0; c < a->cols; c++)
            dst->data[r][c] = a->data[r][c] - b->data[r][c];
    return true;
}

/** Matrix multiply: A × B → dst.  Requires A.cols == B.rows. */
bool CalcMatrix_Mul(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst)
{
    if (a->cols != b->rows) return false;
    dst->rows = a->rows;
    dst->cols = b->cols;
    for (int r = 0; r < a->rows; r++)
        for (int c = 0; c < b->cols; c++) {
            double sum = 0.0;
            for (int k = 0; k < a->cols; k++)
                sum += a->data[r][k] * b->data[k][c];
            dst->data[r][c] = sum;
        }
    return true;
}

/** Scalar × matrix: k * M → dst. */
void CalcMatrix_Scale(double k, const CalcMatrix_t *m, CalcMatrix_t *dst)
{
    dst->rows = m->rows;
    dst->cols = m->cols;
    for (int r = 0; r < m->rows; r++)
        for (int c = 0; c < m->cols; c++)
            dst->data[r][c] = k * m->data[r][c];
}

/** Element-wise negate: -M → dst. */
void CalcMatrix_Negate(const CalcMatrix_t *m, CalcMatrix_t *dst)
{
    dst->rows = m->rows;
    dst->cols = m->cols;
    for (int r = 0; r < m->rows; r++)
        for (int c = 0; c < m->cols; c++)
            dst->data[r][c] = -m->data[r][c];
}

/** Gauss-Jordan inversion: M^-1 → dst.  Returns false if M is singular. */
bool CalcMatrix_Invert(const CalcMatrix_t *m, CalcMatrix_t *dst)
{
    int n = m->rows;
    if (n != m->cols) return false;
    double a[CALC_MATRIX_MAX_DIM][CALC_MATRIX_MAX_DIM * 2];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++)
            a[i][j] = m->data[i][j];
        for (int j = 0; j < n; j++)
            a[i][j + n] = (i == j) ? 1.0 : 0.0;
    }
    for (int col = 0; col < n; col++) {
        int    pivot   = col;
        double max_val = fabs(a[col][col]);
        for (int row = col + 1; row < n; row++) {
            if (fabs(a[row][col]) > max_val) {
                max_val = fabs(a[row][col]);
                pivot   = row;
            }
        }
        if (max_val < CALC_SINGULARITY_EPS) return false;
        if (pivot != col) {
            for (int j = 0; j < 2 * n; j++) {
                double tmp  = a[col][j];
                a[col][j]   = a[pivot][j];
                a[pivot][j] = tmp;
            }
        }
        double diag = a[col][col];
        for (int j = 0; j < 2 * n; j++)
            a[col][j] /= diag;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double factor = a[row][col];
            for (int j = 0; j < 2 * n; j++)
                a[row][j] -= factor * a[col][j];
        }
    }
    dst->rows = n;
    dst->cols = n;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            dst->data[i][j] = a[i][j + n];
    return true;
}
