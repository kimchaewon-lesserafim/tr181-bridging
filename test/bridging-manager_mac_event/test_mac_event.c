/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <string.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxd/amxd_object_event.h>
#include <amxb/amxb_register.h>
#include <amxut/amxut_bus.h>
#include <amxut/amxut_util.h>
#include <amxut/amxut_verify.h>

#include "common_functions.h"
#include "mock.h"

#include "bridging.h"

#include "dm_bridging_mac_event.h"

#include "test_mac_event.h"

static amxd_dm_t* dm = NULL;
static amxo_parser_t* parser = NULL;
static amxb_bus_ctx_t* ctx = NULL;

static const char* odl_config = "mock.odl";
static const char* odl_defs = "../../odl/tr181-bridging_definition.odl";
static const char* odl_mock_netmodel = "../common/mock_netmodel.odl";
static const char* odl_mock_netdev = "mock_netdev.odl";
static const char* odl_mock_switch = "mock_switch.odl";
static const char* odl_mock_ethernet = "mock_ethernet.odl";

static amxd_status_t _netmodel_getResult(UNUSED amxd_object_t* object,
                                         UNUSED amxd_function_t* func,
                                         UNUSED amxc_var_t* args,
                                         amxc_var_t* ret) {
    amxc_var_t* return_value = mock_ptr_type(amxc_var_t*);
    amxc_var_move(ret, return_value);
    amxc_var_delete(&return_value);

    return amxd_status_ok;
}

int test_dm_setup_part_1(void** state) {
    amxd_object_t* root = NULL;

    amxut_bus_setup(state);
    dm = amxut_bus_dm();
    parser = amxut_bus_parser();
    root = amxd_dm_get_root(dm);
    ctx = amxut_bus_ctx();
    assert_non_null(dm);
    assert_non_null(parser);
    assert_non_null(root);
    assert_non_null(ctx);

    resolver_add_all_functions(parser);
    // Replace common getResult function
    assert_int_equal(amxo_resolver_ftab_remove(parser, "getResult"), 0);
    assert_int_equal(amxo_resolver_ftab_add(parser, "getResult",
                                            AMXO_FUNC(_netmodel_getResult)), 0);

    assert_int_equal(amxo_parser_parse_file(parser, odl_mock_switch, root), 0);
    assert_int_equal(amxo_parser_parse_file(parser, odl_mock_ethernet, root), 0);
    assert_int_equal(amxo_parser_parse_file(parser, odl_mock_netdev, root), 0);
    assert_int_equal(amxo_parser_parse_file(parser, odl_mock_netmodel, root), 0);
    assert_int_equal(amxo_parser_parse_file(parser, odl_config, root), 0);
    assert_int_equal(amxo_parser_parse_file(parser, odl_defs, root), 0);

    assert_int_equal(_bridge_main(AMXO_START, amxut_bus_dm(), amxut_bus_parser()), 0);

    return 0;
}

static int test_dm_setup_part_2(void) {
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    amxc_var_t* netmodel_data = NULL;
    amxc_var_t data;

    amxc_var_init(&data);

    // Handle instance-added events
    // Netmodel callback for br-lan -> expects a boolean
    amxc_var_new(&netmodel_data);
    amxc_var_set(bool, netmodel_data, false);
    will_return(_netmodel_getResult, netmodel_data);

    // Netmodel callback for eth1 -> has a netdev interface
    amxc_var_new(&netmodel_data);
    amxc_var_set(cstring_t, netmodel_data, "eth1");
    will_return(_netmodel_getResult, netmodel_data);

    // intf is down
    amxc_var_new(&netmodel_data);
    amxc_var_set(bool, netmodel_data, false);
    will_return(_netmodel_getResult, netmodel_data);

    // Netmodel callback for eth2 -> has no netdev interface
    amxc_var_new(&netmodel_data);
    amxc_var_set_type(netmodel_data, AMXC_VAR_ID_NULL);
    will_return(_netmodel_getResult, netmodel_data);

    // intf is down
    amxc_var_new(&netmodel_data);
    amxc_var_set(bool, netmodel_data, false);
    will_return(_netmodel_getResult, netmodel_data);

    // Netmodel callback for eth3 (CPU port) -> has a netdev interface
    amxc_var_new(&netmodel_data);
    amxc_var_set(cstring_t, netmodel_data, "eth3");
    will_return(_netmodel_getResult, netmodel_data);

    // intf is down
    amxc_var_new(&netmodel_data);
    amxc_var_set(bool, netmodel_data, false);
    will_return(_netmodel_getResult, netmodel_data);

    // Netmodel callback for br-guest -> expects a boolean
    amxc_var_new(&netmodel_data);
    amxc_var_set(bool, netmodel_data, false);
    will_return(_netmodel_getResult, netmodel_data);

    // Netmodel callback for eth_port2_vlan -> intf is down
    amxc_var_new(&netmodel_data);
    amxc_var_set(bool, netmodel_data, false);
    will_return(_netmodel_getResult, netmodel_data);

    amxut_bus_handle_events();

    // Verify that object has private data now, but no subscription because no interface
    // was discovered yet
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth1.");
    assert_non_null(object);
    assert_non_null(object->priv);
    port_info = (port_info_t*) object->priv;
    assert_null(port_info->mac_subscription);

    amxc_var_clean(&data);
    return 0;
}

int test_dm_setup_full(void** state) {
    test_dm_setup_part_1(state);
    test_dm_setup_part_2();
    return 0;
}

int test_dm_teardown(void** state) {
    assert_int_equal(_bridge_main(AMXO_STOP, amxut_bus_dm(), amxut_bus_parser()), 0);
    amxut_bus_handle_events();

    amxut_bus_teardown(state);

    return 0;
}

void test_bridging_starting_events(UNUSED void** state) {
    // Correctly setting everything up starting from the defaults is really a test on its own,
    // but because this is generally needed for all following tests, the whole setup is grouped
    // together in test_dm_setup_full
    test_dm_setup_part_2();
}

static void test_mac_event_cb(UNUSED const char* sig_name,
                              const amxc_var_t* data,
                              UNUSED void* priv) {
    amxc_var_dump(data, STDOUT_FILENO);
    check_expected(data);
}

static void test_add_bridge_table_entry(const char* object) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "%s", object);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_value(cstring_t, &trans, "MACAddress", "11:22:33:44:55:66");
    assert_int_equal(amxd_trans_apply(&trans, dm), 0);
    amxut_bus_handle_events();

    amxd_trans_clean(&trans);
}

static void test_del_bridge_table_entry(const char* template, const uint32_t index) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "%s", template);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_del_inst(&trans, index, NULL);
    assert_int_equal(amxd_trans_apply(&trans, dm), 0);
    amxut_bus_handle_events();

    amxd_trans_clean(&trans);
}

void test_port_up_subscribes_and_emits_event(UNUSED void** state) {
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    amxc_var_t* expected_variant = amxut_util_read_json_from_file("./expected_data/discovered_event1.json");
    int rv = 0;
    amxc_var_t data;

    // Subscribe to MACEvent!
    rv = amxb_subscribe(ctx, "Bridging.", "notification == 'MACEvent!'", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    // Get the right private data
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth1.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    // Port goes up
    amxc_var_init(&data);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    // Check that subscription is created
    assert_non_null(port_info->mac_subscription);

    // Add NetDev BridgeTable entry
    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    test_add_bridge_table_entry("NetDev.Link.1.BridgeTable.");

    // Set next interface up
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth2.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    // Check that subscription is created
    assert_non_null(port_info->mac_subscription);

    // Add Switch.Port BridgeTable entry
    expected_variant = amxut_util_read_json_from_file("./expected_data/discovered_event2.json");
    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    test_add_bridge_table_entry("Switch.Port.1.BridgeTable.Entry.");

    // Cleanup subscription
    rv = amxb_unsubscribe(ctx, "Bridging.", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    amxc_var_clean(&data);
}

void test_change_ports_emits_events(UNUSED void** state) {
    amxc_var_t* expected_variant = amxut_util_read_json_from_file("./expected_data/change-port_event1.json");
    const char* netdev_obj = "NetDev.Link.1.BridgeTable.";
    const char* switch_obj = "Switch.Port.1.BridgeTable.Entry.";
    amxd_object_t* object_1 = NULL;
    amxd_object_t* object_2 = NULL;
    port_info_t* port_info_1 = NULL;
    port_info_t* port_info_2 = NULL;
    int rv = 0;
    amxc_var_t data;

    // Get the right private data
    object_1 = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth1.");
    assert_non_null(object_1);
    port_info_1 = (port_info_t*) object_1->priv;
    assert_non_null(port_info_1);
    object_2 = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth2.");
    assert_non_null(object_2);
    port_info_2 = (port_info_t*) object_2->priv;
    assert_non_null(port_info_2);

    // Set first interface up
    amxc_var_init(&data);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info_1);

    // Add NetDev BridgeTable entry
    test_add_bridge_table_entry(netdev_obj);

    // Subscribe to MACEvent!
    rv = amxb_subscribe(ctx, "Bridging.", "notification == 'MACEvent!'", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    // Del NetDev BridgeTable entry
    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    test_del_bridge_table_entry(netdev_obj, 1);

    // Set eth1 down and eth2 up
    amxc_var_set(bool, &data, false);
    dm_bridging_mac_event_port_up(NULL, &data, port_info_1);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info_2);

    // Add Switch.Port BridgeTable entry (on eth2)
    expected_variant = amxut_util_read_json_from_file("./expected_data/discovered_event2.json");
    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    test_add_bridge_table_entry(switch_obj);

    // Cleanup subscription
    rv = amxb_unsubscribe(ctx, "Bridging.", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    amxc_var_clean(&data);
}

void test_event_contains_cpu_port_info(UNUSED void** state) {
    amxc_var_t* expected_variant = amxut_util_read_json_from_file("./expected_data/cpu-port-event.json");
    const char* netdev_obj = "NetDev.Link.2.BridgeTable.";
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    int rv = 0;
    amxc_var_t data;

    // Get the right private data
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth3.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    // Set CPU port up
    amxc_var_init(&data);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    // Subscribe to MACEvent!
    rv = amxb_subscribe(ctx, "Bridging.", "notification == 'MACEvent!'", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    // Add NetDev BridgeTable entry
    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    test_add_bridge_table_entry(netdev_obj);

    // Cleanup subscription
    rv = amxb_unsubscribe(ctx, "Bridging.", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    amxc_var_clean(&data);
}

void test_send_event_when_bridge_table_exists(UNUSED void** state) {
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    amxc_var_t* expected_variant = amxut_util_read_json_from_file("./expected_data/table-exists-event.json");
    const char* netdev_obj = "NetDev.Link.1.BridgeTable.";
    int rv = 0;
    amxc_var_t data;

    // Get the right private data
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth1.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    // Add NetDev BridgeTable entry
    test_add_bridge_table_entry(netdev_obj);

    // Subscribe to MACEvent!
    rv = amxb_subscribe(ctx, "Bridging.", "notification == 'MACEvent!'", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    // Set interface up
    amxc_var_init(&data);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    amxut_bus_handle_events();

    // Cleanup subscription
    rv = amxb_unsubscribe(ctx, "Bridging.", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    amxc_var_clean(&data);
}

void test_port_removed_deletes_subscription(UNUSED void** state) {
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    const char* switch_obj = "Switch.Port.1.BridgeTable.Entry.";
    int rv = 0;
    amxc_var_t data;
    amxc_var_t ret;
    amxc_var_t* netmodel_data = NULL;

    amxc_var_init(&data);
    amxc_var_init(&ret);

    // Get the right private data
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth2.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    // Set interface up
    amxc_var_init(&data);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    // Subscribe to MACEvent!
    rv = amxb_subscribe(ctx, "Bridging.", "notification == 'MACEvent!'", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    // Delete bridge port
    amxb_del(amxut_bus_ctx(), "Bridging.Bridge.1.Port.", 0, "eth2", &ret, 5);

    // Deleted port will reapply config for all ports
    // Netmodel callback for eth1 -> has a netdev interface
    amxc_var_new(&netmodel_data);
    amxc_var_set(cstring_t, netmodel_data, "eth1");
    will_return(_netmodel_getResult, netmodel_data);

    // Netmodel callback for eth3 (CPU port) -> has a netdev interface
    amxc_var_new(&netmodel_data);
    amxc_var_set(cstring_t, netmodel_data, "eth3");
    will_return(_netmodel_getResult, netmodel_data);

    amxut_bus_handle_events();

    // Add NetDev BridgeTable entry and expect no event
    test_add_bridge_table_entry(switch_obj);

    // Cleanup subscription
    rv = amxb_unsubscribe(ctx, "Bridging.", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    amxc_var_clean(&ret);
    amxc_var_clean(&data);
}

void test_guest_bridge_emits_event(UNUSED void** state) {
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    amxc_var_t* expected_variant = amxut_util_read_json_from_file("./expected_data/guest-event.json");
    const char* netdev_obj = "NetDev.Link.3.BridgeTable.";
    int rv = 0;
    amxc_var_t data;

    // Get the right private data
    object = amxd_dm_findf(dm, "Bridging.Bridge.guest.Port.eth_port2_vlan.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    // Set interface up
    amxc_var_init(&data);
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    // Subscribe to MACEvent!
    rv = amxb_subscribe(ctx, "Bridging.", "notification == 'MACEvent!'", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    // Add NetDev BridgeTable entry
    expect_check(test_mac_event_cb, data, amxut_verify_variant_equal_check, expected_variant);
    test_add_bridge_table_entry(netdev_obj);

    // Cleanup subscription
    rv = amxb_unsubscribe(ctx, "Bridging.", test_mac_event_cb, NULL);
    assert_int_equal(rv, 0);

    amxc_var_clean(&data);
}

void test_get_current_mac_list(UNUSED void** state) {
    amxd_object_t* object = NULL;
    port_info_t* port_info = NULL;
    const char* netdev_obj = "NetDev.Link.1.BridgeTable.";
    amxc_var_t data;
    amxc_var_t args;

    amxc_var_init(&data);
    amxc_var_init(&args);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);

    // Get the right private data
    object = amxd_dm_findf(dm, "Bridging.Bridge.lan.Port.eth1.");
    assert_non_null(object);
    port_info = (port_info_t*) object->priv;
    assert_non_null(port_info);

    // Do nothing when port is down (no subscription)
    assert_int_equal(_Port_GetMACList(object, NULL, &args, NULL), 0);

    // Set interface up
    amxc_var_set(bool, &data, true);
    dm_bridging_mac_event_port_up(NULL, &data, port_info);

    // Can return empty table
    assert_int_equal(_Port_GetMACList(object, NULL, &args, NULL), 0);
    amxc_var_dump(&args, STDOUT_FILENO);
    assert_null(GETP_ARG(&args, "mac_list.0"));

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);

    // Add NetDev BridgeTable entry
    test_add_bridge_table_entry(netdev_obj);

    // Can return a mac address
    assert_int_equal(_Port_GetMACList(object, NULL, &args, NULL), 0);
    amxc_var_dump(&args, STDOUT_FILENO);
    assert_non_null(GETP_ARG(&args, "mac_list.0"));

    amxc_var_clean(&data);
    amxc_var_clean(&args);
}
