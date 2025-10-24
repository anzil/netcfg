/*
 * bond.c - Bonding configuration for debian-installer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 */

#include "netcfg.h"
#include <debian-installer.h>

int netcfg_configure_bonding(struct debconfclient *client, char **interface)
{
    FILE *fp;
    int mode = 0;
    char *bonding_iface, *slaves, *slave, *ptr;
    char cmd[200];
    char sysfs_path[100];

    debconf_get(client, "netcfg/bonding");
    if (strlen(client->value) == 0)
        return 0;

    bonding_iface = strdup(client->value);

    debconf_get(client, "netcfg/bonding_mode");

    if (strcmp(client->value, "balance-rr") == 0 || strcmp(client->value, "0") == 0)
        mode = 0;
    else if (strcmp(client->value, "active-backup") == 0 || strcmp(client->value, "1") == 0)
        mode = 1;
    else if (strcmp(client->value, "balance-xor") == 0 || strcmp(client->value, "2") == 0)
        mode = 2;
    else if (strcmp(client->value, "broadcast") == 0 || strcmp(client->value, "3") == 0)
        mode = 3;
    else if (strcmp(client->value, "802.3ad") == 0 || strcmp(client->value, "4") == 0)
        mode = 4;
    else if (strcmp(client->value, "balance-tlb") == 0 || strcmp(client->value, "5") == 0)
        mode = 5;
    else if (strcmp(client->value, "balance-alb") == 0 || strcmp(client->value, "6") == 0)
        mode = 6;

    debconf_get(client, "netcfg/bonding_slaves");

    if (strlen(client->value) == 0)
        slaves = strdup(*interface);
    else
        slaves = strdup(client->value);

    di_info("Creating bonding %s with mode=%d, slaves=%s", bonding_iface, mode, slaves);

    snprintf(cmd, sizeof(cmd), "modprobe bonding mode=%d miimon=100 max_bonds=0", mode);

    if (di_exec_shell_log(cmd)) {
        di_error("Could not modprobe bonding module");
        goto err_ret;
    }

    if ((fp = file_open("/sys/class/net/bonding_masters", "w"))) {
        fprintf(fp, "+%s", bonding_iface);
        fclose(fp);
    } else {
        di_error("Could not open sysfs bonding_masters file");
        goto err_ret;
    }

    snprintf(sysfs_path, sizeof(sysfs_path), "/sys/class/net/%s/bonding/slaves", bonding_iface);

    if (!(fp = file_open(sysfs_path, "w"))) {
        di_error("Could not open sysfs %s/bonding/slaves file", bonding_iface);
        goto err_ret;
    }

    ptr = slaves;
    while((slave = strtok_r(ptr, " ,", &ptr)) != NULL) {
        snprintf(cmd, sizeof(cmd), "ip link set %s down", slave);
        if (di_exec_shell_log(cmd))
            di_error("Unable to set interface '%s' down.", slave);
        else
          fprintf(fp, "+%s\n", slave);
    }
    fclose(fp);

    snprintf(cmd, sizeof(cmd), "ip link set %s up", bonding_iface);
    if (di_exec_shell_log(cmd)) {
        di_error("Unable to up the bonding interface '%s'", bonding_iface);
        goto err_ret;
    }

    free(slaves);
    free(*interface);
    *interface = bonding_iface;

    return 0;

err_ret:
    free(slaves);
    free(bonding_iface);

    return 1;
}
