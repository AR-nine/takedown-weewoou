/* Both sector grids have 169 columns and use the same record ABI.
 * Specialize their head table, stream array and material callback at compile time. */
#define TD_MAIN_SECTOR 1
#include "../../td_visibility.h"
#undef TD_MAIN_SECTOR
