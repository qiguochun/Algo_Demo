#include <stdlib.h>
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_BiquadLpf2.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Rms.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Pll.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_inv/sim_inv.h"

extern sim_inv_t inverter;
extern float inv_vol;

ALGOFW_PLATFORM_IMPORT(timer20k);

ALGOFW_COMP_SIGSIN_P_VAR_CREATE(sigsin_unit, 50.0f * 2.0f * 3.1415926f, 1.0f, 20000);
ALGOFW_COMP_SIGSIN_P_VAR_CREATE(sigsin_irq, 50.0f * 2.0f * 3.1415926f, 325.0f, 20000);
ALGOFW_COMP_SIGSIN_P_VAR_CREATE(sigsin_100, 100.0f * 2.0f * 3.1415926f, 40.0f, 20000);


ALGOFW_COMP_RMS_F32_CREATE(grid_vol_rms, 20000, 0, 40, 60, 2);

ALGOFW_COMP_BIQUADLPF2_F32_CREATE(grid_cur_filter, 20000, 50.0f, 0.707f);

ALGOFW_COMP_PLL_F32_CREATE(grid_cur_pll, 50.0f * 2.0f * 3.1415926f, 0.00005f);

AlgoFw_Sign_t sign1 = {
    .component = (ALgoFw_Component_t*)&sigsin_irq,
    .input = NULL
};

AlgoFw_Sign_t sign2 = {
    .component = (ALgoFw_Component_t*)&grid_cur_pll,
    .input = (sigsin_irq.output)
};

AlgoFw_Sign_t sign3 = {
    .component = (ALgoFw_Component_t*)&grid_vol_rms,
    .input = &inv_vol
};

AlgoFw_Sign_t sign4 = {
    .component = (ALgoFw_Component_t*)&sigsin_unit,
    .input = NULL
};

AlgoFw_Sign_t sign5 = {
    .component = (ALgoFw_Component_t*)&sigsin_100,
    .input = NULL
};

ALGOFW_SIGN_P_VAR_REGISTER(&sign1, grid_cur, timer20k, 0);
ALGOFW_SIGN_F_REGISTER(&sign3, grid_cur_rms, timer20k, 1);
ALGOFW_SIGN_F_REGISTER(&sign2, grid_cur_pll, timer20k, 1);
ALGOFW_SIGN_F_REGISTER(&sign4, sigsin_unit, timer20k, 2);
ALGOFW_SIGN_F_REGISTER(&sign5, sigsin_2, timer20k, 3);