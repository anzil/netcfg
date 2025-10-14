#ifndef _NETWORKD_CONF_H
#define _NETWORKD_CONF_H

#include "netcfg.h"

/* Constants for maximum size for networkd config fields. */
#define NETWORKD_MAX_LEN_BUF     1024 /* Max len for most buffers */

/* Some networkd default values. */
#define NETWORKD_CONFIG_FILE_PATH          "/etc/systemd/network"
#define NETWORKD_INSTALLER_FILE            "00-installer-config.network"

/* Public functions */
void networkd_write_configuration(const struct netcfg_interface *niface);

#endif
