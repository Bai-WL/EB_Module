#include "bsp_gd32f303xx_module.h"

static module_type_t current_module_type = MODULE_TYPE_EB16X;
static const module_interface_t *current_module_interface = NULL;

/* 模块初始化 */
void module_init(module_type_t type)
{
    current_module_type = type;

    switch (type)
    {
    case MODULE_TYPE_EB16X:
        current_module_interface = eb16x_get_interface();
        break;
    case MODULE_TYPE_EB16YT:
        current_module_interface = eb16yt_get_interface();
        break;
    case MODULE_TYPE_EB16YTP:
        current_module_interface = eb16ytp_get_interface();
        break;
    case MODULE_TYPE_EB8X8YT:
        current_module_interface = eb8x8yt_get_interface();
        break;
    case MODULE_TYPE_EB8X8YTP:
        current_module_interface = eb8x8ytp_get_interface();
        break;
    case MODULE_TYPE_EB8YT:
        current_module_interface = eb8yt_get_interface();
        break;
    case MODULE_TYPE_EB8YR:
        current_module_interface = eb8yr_get_interface();
        break;
    case MODULE_TYPE_EB4A4D:
        current_module_interface = eb4a4d_get_interface();
        break;
    case MODULE_TYPE_EB4T:
        break;
    default:
        /* 默认EB16X */
        current_module_type = MODULE_TYPE_EB16X;
        current_module_interface = eb16x_get_interface();
        break;
    }

    /* 初始化 */
    if (current_module_interface != NULL && current_module_interface->init != NULL)
    {
        current_module_interface->init();
    }
}

const module_interface_t *module_get_interface(void)
{
    return current_module_interface;
}

module_type_t module_get_current_type(void)
{
    return current_module_type;
}

void module_read_inputs(void)
{
    if (current_module_interface != NULL && current_module_interface->read_inputs_fliter != NULL)
    {
        current_module_interface->read_inputs_fliter();
    }
}

void module_fliter_input_handler(void)
{
    if (current_module_interface != NULL && current_module_interface->fliter_handler != NULL)
    {
        current_module_interface->fliter_handler();
    }
}
