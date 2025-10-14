#!/bin/sh

TWEAKED_DIR=test/mock_paths/tweaked
TWEAKED_SCRIPT="$TWEAKED_DIR/55netcfg-copy-config"
MOCK_PATH=test/mock_paths
MOCK_TARGET=$MOCK_PATH/target

grab_setting() {
    eval "$(grep '^'"$1"'=' finish-install.d/55netcfg-copy-config)"
}

grab_setting FILE_INTERFACES
grab_setting FILE_PATH_NM_CONFIG
grab_setting FILE_PATH_NETPLAN_CONFIG

# mock commands
logger() {
    shift 2
    echo "$@" >&2
}

db_get() {
    if [ netcfg/target_network_config = "$1" ]; then
        RET="$MOCK_NETCFG"
    else
        echo "db_get called with '$*'" >&2
        exit 1
    fi
}

db_set() {
    if [ netcfg/target_network_config = "$1" ]; then
        MOCK_NETCFG="$2"
    else
        echo "db_set called with '$*'" >&2
        exit 1
    fi
}

in_target() {
    echo "$@" | grep -Eq "$IN_TARGET_PATTERN"
}
alias in-target=in_target

cp() {
    #echo "cp $@" >&2
    target=$(eval "echo \${$#}";)
    if [ "$1" != "${1%/\*}" ]; then
        touch "$2/_wildcard_copy_mocked"
    else
        case "$target" in
            */) touch "${target}_some_files_would_be_copied" ;;
            *)  touch "$target" ;;
        esac
    fi
}

netcfg() {
    if [ "write_loopback" = "$1" ]; then
        touch "$MOCK_TARGET/_netcfg_write_loopback_flag"
    else
        echo "netcfg called with '$*'" >&2
        exit 1
    fi
}

files_in_mock_dir() {
    [ "$(find "$MOCK_TARGET/$1" -type f -print -quit)" ]
}

# shunit2 functions
oneTimeSetUp() {
    mkdir -p $TWEAKED_DIR
    sed -E -e '\%^\..*/confmodule%s/^/#/' \
        -e '/^FILE_NETCFG_CONNECTION_TYPE=/s/^/#/' \
        -e 's%(/target\b)%'"$MOCK_PATH"'\1%' \
        finish-install.d/55netcfg-copy-config > $TWEAKED_SCRIPT
}

setUp() {
    rm -rf $MOCK_TARGET
    mkdir -p "$MOCK_TARGET/$(dirname "$FILE_INTERFACES")"

    MOCK_NETCFG=
    printf "connection type:ethernet\nsecurity:none\n" > test/mock_paths/tweaked/connection_type
    FILE_NETCFG_CONNECTION_TYPE=test/mock_paths/tweaked/connection_type
}

oneTimeTearDown() {
    rm -fr "$TWEAKED_DIR" "$MOCK_TARGET" "${MOCK_PATH:?}/etc"
}



test_MissingConnectionType()
{
    FILE_NETCFG_CONNECTION_TYPE=/this/does/not/exist

    output=$(. $TWEAKED_SCRIPT 2>&1)

    assertEquals "exit code" 0 $?
    assertContains "$output" "/this/does/not/exist not found"
}

test_SecureWireless() {
    printf "connection type:wireless\nsecurity:secured\n" > test/mock_paths/tweaked/connection_type
    MOCK_NETCFG=ifupdown

    touch "$MOCK_TARGET/$FILE_INTERFACES"

    output=$(. $TWEAKED_SCRIPT 2>&1)

    assertEquals "exit code" 0 $?
    assertContains "$output" "secrets"
    assertEquals "restricted permissions for network/interfaces" 600 "$(stat -c%a "$MOCK_TARGET/$FILE_INTERFACES")"
}

test_everything_installed_ifupdown_secure_wireless() {
    IN_TARGET_PATTERN=dpkg-query
    MOCK_NETCFG=ifupdown

    output=$(. $TWEAKED_SCRIPT 2>&1)

    assertEquals "exit code" 0 $?
    assertFalse "NM should not have been copied" "files_in_mock_dir $FILE_PATH_NM_CONFIG"
    assertFalse "network/interfaces should not have been copied" "[ -f \"$MOCK_TARGET/$FILE_INTERFACES\" ]"
}

test_netplan_installed_and_preseeded() {
    IN_TARGET_PATTERN=netplan-generator
    MOCK_NETCFG=netplan

    output=$(. $TWEAKED_SCRIPT)

    assertEquals "exit code" 0 $?
    assertFalse "NM should not have been copied" "files_in_mock_dir $FILE_PATH_NM_CONFIG"
    assertTrue "interfaces mentions netplan" "grep -q \"Netplan\" \"$MOCK_TARGET/$FILE_INTERFACES\""
    assertTrue "netplan should have been copied" "files_in_mock_dir \"/$FILE_PATH_NETPLAN_CONFIG\""
    assertFalse "network-manager file installed despite network-manager not being available" "[ -f \"$MOCK_TARGET/$FILE_PATH_NETPLAN_CONFIG/01-network-manager-all.yaml\" ]"
    # the mock cp doesn't currently install other files, so we don't get to check the perms of e.g. 90-default.yaml
}

test_netplan_installed_and_preseeded_with_nm() {
    IN_TARGET_PATTERN='netplan-generator|network-manager'
    MOCK_NETCFG=netplan

    output=$(. $TWEAKED_SCRIPT)

    assertEquals "exit code" 0 $?
    assertFalse "NM should not have been copied" "files_in_mock_dir $FILE_PATH_NM_CONFIG"
    assertTrue "interfaces mentions netplan" "grep -q \"Netplan\" \"$MOCK_TARGET/$FILE_INTERFACES\""
    assertTrue "netplan should have been copied" "files_in_mock_dir \"/$FILE_PATH_NETPLAN_CONFIG\""
    assertEquals "restricted permissions for netplan config" 600 "$(stat -c%a $MOCK_TARGET/$FILE_PATH_NETPLAN_CONFIG/01-network-manager-all.yaml)"
    # the mock cp doesn't currently install other files, so we don't get to check the perms of e.g. 90-default.yaml
}

test_nm_installed() {
    IN_TARGET_PATTERN=network-manager

    touch "$MOCK_TARGET/$FILE_INTERFACES"

    output=$(. $TWEAKED_SCRIPT)

    assertEquals "exit code" 0 $?
    assertTrue "NM should have been copied" "files_in_mock_dir $FILE_PATH_NM_CONFIG"
    assertTrue "network/interfaces should have been copied" "[ -f \"$MOCK_TARGET/$FILE_INTERFACES\" ]"
    assertTrue "network/interfaces should have been limited to localhost" "[ -f \"$MOCK_TARGET/_netcfg_write_loopback_flag\" ]"
}

test_loopback_preseeded() {
    MOCK_NETCFG=loopback

    output=$(. $TWEAKED_SCRIPT)

    assertEquals "exit code" 0 $?
    assertFalse "NM should not have been copied" "files_in_mock_dir $FILE_PATH_NM_CONFIG"
    assertTrue "network/interfaces should have been copied" "[ -f \"$MOCK_TARGET/$FILE_INTERFACES\" ]"
    assertTrue "network/interfaces should have been limited to localhost" "[ -f \"$MOCK_TARGET/_netcfg_write_loopback_flag\" ]"
}

test_default() {
    output=$(. $TWEAKED_SCRIPT)

    assertEquals "exit code" 0 $?
    assertTrue "NM should have been copied" "files_in_mock_dir $FILE_PATH_NM_CONFIG"
    assertTrue "network/interfaces should have been copied" "[ -f \"$MOCK_TARGET/$FILE_INTERFACES\" ]"
}

# load shunit2
. shunit2
