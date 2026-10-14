
srcfiles_unittest = files(
    'http/crow_getroutes_test.cpp',
    'http/http2_connection_test.cpp',
    'http/http_body_test.cpp',
    'http/http_connection_test.cpp',
    'http/http_response_test.cpp',
    'http/http_server_test.cpp',
    'http/mutual_tls_test.cpp',
    'http/parsing_test.cpp',
    'http/router_test.cpp',
    'http/server_sent_event_test.cpp',
    'http/utility_test.cpp',
    'http/verb_test.cpp',
    'http/zstd_compressor_test.cpp',
    'http/zstd_decompressor_test.cpp',
    'include/async_resolve_test.cpp',
    'include/credential_pipe_test.cpp',
    'include/dbus_privileges_test.cpp',
    'include/http_utility_test.cpp',
    'include/human_sort_test.cpp',
    'include/json_html_serializer_test.cpp',
    'include/multipart_test.cpp',
    'include/ossl_random_test.cpp',
    'include/security_headers_test.cpp',
    'include/sessions_test.cpp',
    'include/ssl_key_handler_test.cpp',
    'include/str_utility_test.cpp',
    'include/webassets_test.cpp',
    'redfish-core/include/dbus_log_watcher_test.cpp',
    'redfish-core/include/event_log_test.cpp',
    'redfish-core/include/event_matches_filter_test.cpp',
    'redfish-core/include/filter_expr_executor_test.cpp',
    'redfish-core/include/filter_expr_parser_test.cpp',
    'redfish-core/include/journal_read_state_test.cpp',
    'redfish-core/include/privileges_test.cpp',
    'redfish-core/include/redfish_aggregator_test.cpp',
    'redfish-core/include/redfish_oem_routing_test.cpp',
    'redfish-core/include/redfish_test.cpp',
    'redfish-core/include/registries_test.cpp',
    'redfish-core/include/snmp_trap_event_clients_test.cpp',
    'redfish-core/include/submit_test_event_test.cpp',
    'redfish-core/include/utils/asset_utils_test.cpp',
    'redfish-core/include/utils/collection_test.cpp',
    'redfish-core/include/utils/dbus_utils_test.cpp',
    'redfish-core/include/utils/dump_utils_test.cpp',
    'redfish-core/include/utils/error_code_test.cpp',
    'redfish-core/include/utils/hex_utils_test.cpp',
    'redfish-core/include/utils/ip_utils_test.cpp',
    'redfish-core/include/utils/json_utils_test.cpp',
    'redfish-core/include/utils/location_utils_test.cpp',
    'redfish-core/include/utils/name_utils_test.cpp',
    'redfish-core/include/utils/pcie_util_test.cpp',
    'redfish-core/include/utils/query_param_test.cpp',
    'redfish-core/include/utils/resource_utils_test.cpp',
    'redfish-core/include/utils/sensor_utils_test.cpp',
    'redfish-core/include/utils/stl_utils_test.cpp',
    'redfish-core/include/utils/sw_utils_test.cpp',
    'redfish-core/include/utils/systems_utils_test.cpp',
    'redfish-core/include/utils/telemetry_utils_test.cpp',
    'redfish-core/include/utils/time_utils_test.cpp',
    'redfish-core/lib/account_service_test.cpp',
    'redfish-core/lib/cable_test.cpp',
    'redfish-core/lib/chassis_test.cpp',
    'redfish-core/lib/ethernet_test.cpp',
    'redfish-core/lib/fabric_test.cpp',
    'redfish-core/lib/fan_test.cpp',
    'redfish-core/lib/led_test.cpp',
    'redfish-core/lib/log_services_test.cpp',
    'redfish-core/lib/manager_diagnostic_data_test.cpp',
    'redfish-core/lib/memory_test.cpp',
    'redfish-core/lib/metadata_test.cpp',
    'redfish-core/lib/metric_report_definition_test.cpp',
    'redfish-core/lib/network_adapter_test.cpp',
    'redfish-core/lib/openbmc_managers_test.cpp',
    'redfish-core/lib/pcie_slots_test.cpp',
    'redfish-core/lib/pcie_test.cpp',
    'redfish-core/lib/power_subsystem_test.cpp',
    'redfish-core/lib/processor_core_test.cpp',
    'redfish-core/lib/processor_operating_config_test.cpp',
    'redfish-core/lib/processor_test.cpp',
    'redfish-core/lib/roles_test.cpp',
    'redfish-core/lib/sensors_test.cpp',
    'redfish-core/lib/service_root_test.cpp',
    'redfish-core/lib/system_test.cpp',
    'redfish-core/lib/systems_logservices_postcode_test.cpp',
    'redfish-core/lib/telemetry_service_test.cpp',
    'redfish-core/lib/thermal_metrics_test.cpp',
    'redfish-core/lib/thermal_subsystem_test.cpp',
    'redfish-core/lib/trigger_test.cpp',
    'redfish-core/lib/update_service_test.cpp',
    'redfish-core/lib/virtual_media_test.cpp',
) + test_sources

if (get_option('tests').allowed())
    gtest = dependency(
        'gtest_main',
        main: true,
        version: '>=1.15.0',
        required: true,
    )
    gmock = dependency('gmock', required: true)
    gtestlib = static_library('gtestlib', dependencies: [gtest, gmock])
    gtestdep = declare_dependency(
        link_with: gtestlib,
        dependencies: [
            gtest.partial_dependency(includes: true),
            gmock.partial_dependency(includes: true),
        ],
    )
    # generate the test executable
    foreach test_src : srcfiles_unittest
        data_dir = fs.parent(meson.current_source_dir()) / fs.parent(test_src)
        test_bin = executable(
            fs.stem(test_src),
            test_src,
            link_with: bmcweblib,
            include_directories: [
                incdir,
                include_directories('..', 'redfish-core/include'),
            ],
            install_dir: bindir,
            dependencies: bmcweb_dependencies + [gtestdep],
            cpp_args: ['-DTEST_DATA_DIR="' + data_dir + '"'],
        )
        test(fs.stem(test_src), test_bin, protocol: 'gtest')
    endforeach
endif

if get_option('fuzz-tests').allowed()
    if cxx.get_id() != 'clang'
        error('fuzz-tests requires clang for -fsanitize=fuzzer support')
    endif
    fuzz_cpp_args = ['-fsanitize=fuzzer-no-link', '-Wno-missing-prototypes']
    fuzz_link_args = ['-fsanitize=fuzzer']
    srcfiles_fuzz = files('http/http_connection_fuzzer.cpp')
    foreach fuzz_src : srcfiles_fuzz
        executable(
            fs.stem(fuzz_src),
            fuzz_src,
            link_with: bmcweblib,
            include_directories: [incdir, include_directories('..')],
            dependencies: bmcweb_dependencies,
            cpp_args: fuzz_cpp_args,
            link_args: fuzz_link_args,
            install: false,
        )
    endforeach
endif
