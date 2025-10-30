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

int netcfg_configure_bonding(struct debconfclient *client, char **interface, char **mode, char **slaves)
{
    FILE *fp;

    debconf_get(client, "netcfg/bonding");
    if (strlen(client->value) == 0) {
        return 0;
    }

    char *bonding_iface = strdup(client->value);

    *mode = "0";
    debconf_get(client, "netcfg/bonding_mode");

    if (strcmp(client->value, "balance-rr") == 0 || strcmp(client->value, "0") == 0) {
        *mode = "0";
    } else if (strcmp(client->value, "active-backup") == 0 || strcmp(client->value, "1") == 0) {
        *mode = "1";
    } else if (strcmp(client->value, "balance-xor") == 0 || strcmp(client->value, "2") == 0) {
        *mode = "2";
    } else if (strcmp(client->value, "broadcast") == 0 || strcmp(client->value, "3") == 0) {
        *mode = "3";
    } else if (strcmp(client->value, "802.3ad") == 0 || strcmp(client->value, "4") == 0) {
        *mode = "4";
    } else if (strcmp(client->value, "balance-tlb") == 0 || strcmp(client->value, "5") == 0) {
        *mode = "5";
    } else if (strcmp(client->value, "balance-alb") == 0 || strcmp(client->value, "6") == 0) {
        *mode = "6";
    }

    debconf_get(client, "netcfg/bonding_slaves");
    free(*slaves);

    if (strlen(client->value) == 0) {
        *slaves = strdup(*interface);
    } else {
        *slaves = strdup(client->value);
    }

    di_info("Creating bonding %s with mode=%s, slaves=%s", bonding_iface, *mode, *slaves);

    char cmd[200];
    snprintf(cmd, sizeof(cmd), "modprobe bonding mode=%s miimon=100 max_bonds=0", *mode);

    if (di_exec_shell_log(cmd)) {
        di_error("Could not modprobe bonding module");
        free(bonding_iface);
        return 1;
    }

    if ((fp = file_open("/sys/class/net/bonding_masters", "w"))) {
      fprintf(fp, "+%s", bonding_iface);
      fclose(fp);
    }

    char sysfs_path[100];
    snprintf(sysfs_path, sizeof(sysfs_path), "/sys/class/net/%s/bonding/slaves", bonding_iface);

    char *rest, *slave, *ptr = *slaves;

    while((slave = strtok_r(ptr, " ,", &rest)) != NULL) {
        ptr = rest;
        snprintf(cmd, sizeof(cmd), "ip link set %s down", slave);
        di_exec_shell_log(cmd);


        if ((fp = file_open(sysfs_path, "w"))) {
            fprintf(fp, "+%s", slave);
            fclose(fp);
        }
    }

    snprintf(cmd, sizeof(cmd), "ip link set %s up", bonding_iface);
    di_exec_shell_log(cmd);

    free(*interface);
    *interface = bonding_iface;

    return 0;
}
