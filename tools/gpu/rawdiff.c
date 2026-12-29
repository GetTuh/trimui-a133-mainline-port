// rawdiff <a> <b>: number of differing bytes, largest difference, differences in the alpha channel
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v) { FILE *a = c > 2 ? fopen(v[1], "rb") : 0, *b = c > 2 ? fopen(v[2], "rb") : 0; if (!a || !b) { puts("MISSING"); return 1; }
	long n = 0, al = 0, i = 0; int m = 0, x, y; while ((x = getc_unlocked(a)) != EOF && (y = getc_unlocked(b)) != EOF) { int d = abs(x - y); if (d) { n++; if (d > m) m = d; if (i % 4 == 3) al++; } i++; }
	printf("%ld bytes, max %d, alpha %ld%s\n", n, m, al, i ? "" : " EMPTY"); }
