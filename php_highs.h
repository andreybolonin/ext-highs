#ifndef PHP_HIGHS_H
#define PHP_HIGHS_H

#include "php.h"
#include <interfaces/highs_c_api.h>

PHP_FUNCTION(highs_solve);
void php_highs_register_model(void);

void *php_highs_create(double seconds, double gap);
void php_highs_destroy(void *h);
void php_highs_metrics(zval *result, void *h, HighsInt status, HighsInt sense,
                       bool mip, bool feasible, double objective, bool fallback);

#endif
