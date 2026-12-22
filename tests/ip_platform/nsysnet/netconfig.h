// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
typedef uint16_t NetConfInterfaceType;
enum { NET_CONF_INTERFACE_TYPE_WIFI, NET_CONF_INTERFACE_TYPE_ETHERNET };
int netconf_init(void);
int netconf_close(void);
int netconf_get_assigned_address(NetConfInterfaceType interface, uint32_t *address);
int netconf_get_assigned_subnet(NetConfInterfaceType interface, uint32_t *mask);
