#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>

#include <debian-installer.h>

#include "networkd-conf.h"

static void networkd_write(FILE *fd, const struct netcfg_interface *interface)
{
    fprintf(fd, "# This is the network config written by debian-installer.\n");
    fprintf(fd, "# For more information, see systemd-networkd(8).\n\n");

    fprintf(fd, "[Match]\n");
    fprintf(fd, "Name=%s\n\n", interface->name);

    fprintf(fd, "[Network]\n");

    // DNS: nameservers and search domain
    if (!empty_str(interface->nameservers[0])) {
        unsigned int i = 0;
        for (i = 0; i < NETCFG_NAMESERVERS_MAX; i++) {
            if (!empty_str(interface->nameservers[i]))
                fprintf(fd, "DNS=%s\n", interface->nameservers[i]);
        }
    }
    if (!empty_str(domain)) {
        fprintf(fd, "Domains=%s\n", domain);
    }

    // DHCP
    if (interface->dhcp == 1) {
        di_debug("Writing DHCP stanza for %s", interface->name);
        fprintf(fd, "DHCP=yes\n");
        fprintf(fd, "IPv6LinkLocalAddressGenerationMode=stable-privacy\n");
        if (!empty_str(interface->dhcp_hostname)) {
            fprintf(fd, "Hostname=%s\n", interface->dhcp_hostname);
        }
    }

    // SLAAC
    if (interface->slaac == 0) {
        di_debug("Writing SLAAC stanza for %s", interface->name);
        fprintf(fd, "IPv6AcceptRA=no\n");
    }

    // Static IP
    // IPv6 is unsupported on point-to-point links, according to
    // "netcfg-static.templates", so we can hardcode a /32 netmask in that case.
    if (interface->address_family == AF_INET || interface->address_family == AF_INET6) {
        di_debug("Writing static IP stanza for %s", interface->name);
        fprintf(fd, "Address=%s/%i\n", interface->ipaddress,
            empty_str(interface->pointopoint) ? interface->masklen : 32);
    }

    // Default gateway
    if (!empty_str(interface->gateway) || !empty_str(interface->pointopoint)) {
        fprintf(fd, "Gateway=%s\n",
            empty_str(interface->pointopoint) ? interface->gateway : interface->pointopoint);
    }
}

/* Write systemd-networkd config file. */
void networkd_write_configuration(const struct netcfg_interface *interface)
{
    FILE    *config_file = NULL;
    char    buffer[NETWORKD_MAX_LEN_BUF] = {0};
    int     is_loopback = (interface->loopback == 1);
    int     is_wireless = is_wireless_iface(interface->name);

    if (is_loopback)
        return; /* Nothing to do */

    if (is_wireless) {
        di_warning("systemd-networkd does not support wireless interfaces.");
        di_debug("Not writing any systemd-networkd configuration.");
        return;
    }

    /* Create the directory for the config file and clear any possible
     * previous files found there. */
    sprintf(buffer, "mkdir -p %s", NETWORKD_CONFIG_FILE_PATH);
    di_exec_shell(buffer);

    /* If the directory exist mkdir will do nothing, so just remove every file
     * there. Rely on the fact that for now netcfg only does config for one
     * interface. */
    sprintf(buffer, "rm %s/*", NETWORKD_CONFIG_FILE_PATH);
    di_exec_shell(buffer);

    /* Open file using its full path. */
    sprintf(buffer, "%s/%s", NETWORKD_CONFIG_FILE_PATH, NETWORKD_INSTALLER_FILE);
    config_file = fopen(buffer, "w");

    if (config_file == NULL) {
        di_info("Unable to open file for writing systemd-networkd configuration: "
                "%s", strerror(errno));
        return;
    }

    networkd_write(config_file, interface);

    fclose(config_file);
}
