// Unit tests of the broker settings check (lib/aura_net/broker_config). Run on the
// computer: pio test -e native
//
// Rule under test (PRD SR-10 with the exception decided 21 Dec 2026): TLS may be off
// only for a LAN test broker; it is required for any hosted broker.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <string>

#include <unity.h>

#include "broker_config.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// ---- isLanHost: private IPv4 ranges ----

void test_lan_10_range_is_lan() {
  TEST_ASSERT_TRUE(isLanHost("10.0.0.0"));
  TEST_ASSERT_TRUE(isLanHost("10.1.2.3"));
  TEST_ASSERT_TRUE(isLanHost("10.255.255.255"));
}

void test_lan_172_16_to_31_is_lan_and_the_edges_are_not() {
  TEST_ASSERT_FALSE(isLanHost("172.15.255.255"));
  TEST_ASSERT_TRUE(isLanHost("172.16.0.0"));
  TEST_ASSERT_TRUE(isLanHost("172.20.5.5"));
  TEST_ASSERT_TRUE(isLanHost("172.31.255.255"));
  TEST_ASSERT_FALSE(isLanHost("172.32.0.0"));
}

void test_lan_192_168_range_is_lan_and_its_neighbors_are_not() {
  TEST_ASSERT_TRUE(isLanHost("192.168.0.1"));
  TEST_ASSERT_TRUE(isLanHost("192.168.1.10"));
  TEST_ASSERT_TRUE(isLanHost("192.168.255.255"));
  TEST_ASSERT_FALSE(isLanHost("192.167.1.1"));
  TEST_ASSERT_FALSE(isLanHost("192.169.1.1"));
}

void test_public_and_special_ipv4_are_not_lan() {
  TEST_ASSERT_FALSE(isLanHost("8.8.8.8"));
  TEST_ASSERT_FALSE(isLanHost("11.0.0.1"));
  TEST_ASSERT_FALSE(isLanHost("9.255.255.255"));
  TEST_ASSERT_FALSE(isLanHost("127.0.0.1"));
  TEST_ASSERT_FALSE(isLanHost("127.1.2.3"));
  TEST_ASSERT_FALSE(isLanHost("169.254.1.1"));
  TEST_ASSERT_FALSE(isLanHost("0.0.0.0"));
  TEST_ASSERT_FALSE(isLanHost("100.64.0.1"));
}

void test_an_octet_above_255_is_not_an_address() {
  TEST_ASSERT_FALSE(isLanHost("192.168.1.256"));
  TEST_ASSERT_FALSE(isLanHost("192.168.256.1"));
  TEST_ASSERT_FALSE(isLanHost("10.0.0.999"));
  TEST_ASSERT_FALSE(isLanHost("10.0.0.1000"));
}

void test_leading_zeros_are_refused_because_some_parsers_read_octal() {
  TEST_ASSERT_FALSE(isLanHost("010.0.0.1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.01.1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.01"));
  TEST_ASSERT_FALSE(isLanHost("192.168.001.1"));
  TEST_ASSERT_FALSE(isLanHost("172.016.0.1"));
  TEST_ASSERT_TRUE(isLanHost("10.0.0.0"));  // a single zero is fine
}

void test_a_malformed_ipv4_is_not_lan() {
  TEST_ASSERT_FALSE(isLanHost("192.168.1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.1.1"));
  TEST_ASSERT_FALSE(isLanHost("192.168..1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1."));
  TEST_ASSERT_FALSE(isLanHost(".192.168.1.1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.1 "));
  TEST_ASSERT_FALSE(isLanHost(" 192.168.1.1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.-1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.+1"));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.1:1883"));
  TEST_ASSERT_FALSE(isLanHost("0xC0.0xA8.0x01.0x01"));
  TEST_ASSERT_FALSE(isLanHost("3232235777"));  // the same address as one number
}

void test_a_lan_address_inside_a_public_name_is_not_lan() {
  TEST_ASSERT_FALSE(isLanHost("192.168.1.1.example.com"));
  TEST_ASSERT_FALSE(isLanHost("10.0.0.1.evil.net"));
}

// ---- isLanHost: names ----

void test_a_name_that_ends_in_dot_local_is_lan() {
  TEST_ASSERT_TRUE(isLanHost("laptop.local"));
  TEST_ASSERT_TRUE(isLanHost("my-laptop.local"));
  TEST_ASSERT_TRUE(isLanHost("a.b.local"));
  TEST_ASSERT_TRUE(isLanHost("x.local"));
}

void test_dot_local_is_case_insensitive() {
  TEST_ASSERT_TRUE(isLanHost("LAPTOP.LOCAL"));
  TEST_ASSERT_TRUE(isLanHost("laptop.Local"));
  TEST_ASSERT_TRUE(isLanHost("Laptop.LoCaL"));
}

void test_other_names_are_not_lan() {
  TEST_ASSERT_FALSE(isLanHost("localhost"));
  TEST_ASSERT_FALSE(isLanHost("example.com"));
  TEST_ASSERT_FALSE(isLanHost("abc123.ala.eu-central-1.emqxsl.com"));
  TEST_ASSERT_FALSE(isLanHost("local"));
  TEST_ASSERT_FALSE(isLanHost("laptop.localdomain"));
  TEST_ASSERT_FALSE(isLanHost("laptop.local.example.com"));
  TEST_ASSERT_FALSE(isLanHost("laptoplocal"));
  TEST_ASSERT_FALSE(isLanHost("laptop.lan"));
  TEST_ASSERT_FALSE(isLanHost("laptop.home"));
}

void test_dot_local_alone_or_with_an_empty_label_is_not_lan() {
  TEST_ASSERT_FALSE(isLanHost(".local"));
  TEST_ASSERT_FALSE(isLanHost("..local"));
  TEST_ASSERT_FALSE(isLanHost("a..local"));
  TEST_ASSERT_FALSE(isLanHost(".a.local"));
}

void test_a_trailing_dot_is_not_lan() {
  TEST_ASSERT_FALSE(isLanHost("laptop.local."));
  TEST_ASSERT_FALSE(isLanHost("laptop.local.."));
  TEST_ASSERT_FALSE(isLanHost("192.168.1.1."));
}

void test_odd_characters_in_a_local_name_are_not_lan() {
  TEST_ASSERT_FALSE(isLanHost("lap top.local"));
  TEST_ASSERT_FALSE(isLanHost("laptop@evil.com#.local"));
  TEST_ASSERT_FALSE(isLanHost("lap/top.local"));
  TEST_ASSERT_FALSE(isLanHost("laptop.local:1883"));
  TEST_ASSERT_FALSE(isLanHost("laptop.local\n"));
}

void test_empty_and_null_are_not_lan() {
  TEST_ASSERT_FALSE(isLanHost(""));
  TEST_ASSERT_FALSE(isLanHost(nullptr));
}

void test_a_300_character_name_is_not_lan_and_does_not_crash() {
  std::string longName(300 - 6, 'a');
  longName += ".local";
  TEST_ASSERT_EQUAL_UINT32(300, longName.size());
  TEST_ASSERT_FALSE(isLanHost(longName.c_str()));
  std::string longAddress(300, '1');
  TEST_ASSERT_FALSE(isLanHost(longAddress.c_str()));
}

void test_a_name_of_the_longest_allowed_size_is_lan() {
  std::string name(kMaxHostLength - 6, 'a');  // one label would be too long for DNS
  name.replace(60, 1, ".");                  // but this check only looks at the total
  name += ".local";
  TEST_ASSERT_EQUAL_UINT32(kMaxHostLength, name.size());
  TEST_ASSERT_TRUE(isLanHost(name.c_str()));
  name.insert(0, "a");
  TEST_ASSERT_EQUAL_UINT32(kMaxHostLength + 1, name.size());
  TEST_ASSERT_FALSE(isLanHost(name.c_str()));
}

// ---- checkBrokerConfig ----

void test_tls_to_a_hosted_broker_is_ok() {
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::Ok),
                    static_cast<int>(checkBrokerConfig("abc.ala.emqxsl.com", 8883, true, false)));
}

void test_tls_to_a_lan_broker_is_ok() {
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::Ok),
                    static_cast<int>(checkBrokerConfig("laptop.local", 8883, true, false)));
}

void test_plain_mqtt_to_a_lan_broker_is_ok() {
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::Ok),
                    static_cast<int>(checkBrokerConfig("192.168.1.10", 1883, false, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::Ok),
                    static_cast<int>(checkBrokerConfig("laptop.local", 1883, false, false)));
}

void test_plain_mqtt_to_a_host_that_is_not_lan_is_refused() {
  const char *hosts[] = {"abc.ala.emqxsl.com", "8.8.8.8", "localhost", "127.0.0.1", "", "172.32.0.1"};
  for (const char *host : hosts) {
    TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::PlainToNonLan),
                      static_cast<int>(checkBrokerConfig(host, 1883, false, false)));
  }
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::PlainToNonLan),
                    static_cast<int>(checkBrokerConfig(nullptr, 1883, false, false)));
}

void test_port_zero_is_refused_with_and_without_tls() {
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::PortZero),
                    static_cast<int>(checkBrokerConfig("laptop.local", 0, true, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::PortZero),
                    static_cast<int>(checkBrokerConfig("192.168.1.10", 0, false, false)));
}

void test_a_custom_ca_without_tls_is_refused() {
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::CustomCaWithoutTls),
                    static_cast<int>(checkBrokerConfig("192.168.1.10", 1883, false, true)));
}

void test_a_custom_ca_with_tls_is_ok() {
  TEST_ASSERT_EQUAL(static_cast<int>(BrokerCheck::Ok),
                    static_cast<int>(checkBrokerConfig("laptop.local", 8883, true, true)));
}

void test_a_refused_config_never_comes_back_ok_when_several_rules_fail() {
  // Plain to a hosted broker with a custom CA and port 0: refused for one of the reasons.
  TEST_ASSERT_NOT_EQUAL(static_cast<int>(BrokerCheck::Ok),
                        static_cast<int>(checkBrokerConfig("example.com", 0, false, true)));
}

void test_every_reason_has_a_text_and_ok_is_not_a_reason() {
  TEST_ASSERT_EQUAL_STRING("ok", brokerCheckText(BrokerCheck::Ok));
  TEST_ASSERT_EQUAL_STRING("plain MQTT is only allowed to a LAN broker",
                           brokerCheckText(BrokerCheck::PlainToNonLan));
  TEST_ASSERT_TRUE(strlen(brokerCheckText(BrokerCheck::PortZero)) > 0);
  TEST_ASSERT_TRUE(strstr(brokerCheckText(BrokerCheck::PortZero), "port") != nullptr);
  TEST_ASSERT_TRUE(strstr(brokerCheckText(BrokerCheck::CustomCaWithoutTls), "TLS") != nullptr);
  TEST_ASSERT_TRUE(strlen(brokerCheckText(static_cast<BrokerCheck>(99))) > 0);
}

// ---- buildBrokerUri ----

void test_the_uri_with_tls_is_mqtts() {
  char out[64];
  TEST_ASSERT_TRUE(buildBrokerUri(out, sizeof(out), "abc.ala.emqxsl.com", 8883, true));
  TEST_ASSERT_EQUAL_STRING("mqtts://abc.ala.emqxsl.com:8883", out);
}

void test_the_uri_without_tls_is_mqtt() {
  char out[64];
  TEST_ASSERT_TRUE(buildBrokerUri(out, sizeof(out), "192.168.1.10", 1883, false));
  TEST_ASSERT_EQUAL_STRING("mqtt://192.168.1.10:1883", out);
}

void test_the_uri_takes_the_highest_port() {
  char out[64];
  TEST_ASSERT_TRUE(buildBrokerUri(out, sizeof(out), "h.local", 65535, true));
  TEST_ASSERT_EQUAL_STRING("mqtts://h.local:65535", out);
}

void test_the_uri_fits_exactly_and_one_byte_less_fails() {
  const char *expected = "mqtt://h.local:1883";
  const size_t need = strlen(expected) + 1;
  char out[64];
  TEST_ASSERT_TRUE(buildBrokerUri(out, need, "h.local", 1883, false));
  TEST_ASSERT_EQUAL_STRING(expected, out);
  TEST_ASSERT_FALSE(buildBrokerUri(out, need - 1, "h.local", 1883, false));
  TEST_ASSERT_EQUAL_STRING("", out);  // a failed build leaves an empty string
}

void test_a_host_that_is_too_long_fails() {
  std::string host(300, 'a');
  char out[96];
  TEST_ASSERT_FALSE(buildBrokerUri(out, sizeof(out), host.c_str(), 8883, true));
  TEST_ASSERT_EQUAL_STRING("", out);
}

void test_the_uri_with_null_or_empty_arguments_fails() {
  char out[64] = {'X', 0};
  TEST_ASSERT_FALSE(buildBrokerUri(nullptr, sizeof(out), "h.local", 1883, true));
  TEST_ASSERT_FALSE(buildBrokerUri(out, 0, "h.local", 1883, true));
  TEST_ASSERT_FALSE(buildBrokerUri(out, sizeof(out), nullptr, 1883, true));
  TEST_ASSERT_EQUAL_STRING("", out);
  out[0] = 'X';
  TEST_ASSERT_FALSE(buildBrokerUri(out, sizeof(out), "", 1883, true));
  TEST_ASSERT_EQUAL_STRING("", out);
  out[0] = 'X';
  TEST_ASSERT_FALSE(buildBrokerUri(out, sizeof(out), "h.local", 0, true));
  TEST_ASSERT_EQUAL_STRING("", out);
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_lan_10_range_is_lan);
  RUN_TEST(test_lan_172_16_to_31_is_lan_and_the_edges_are_not);
  RUN_TEST(test_lan_192_168_range_is_lan_and_its_neighbors_are_not);
  RUN_TEST(test_public_and_special_ipv4_are_not_lan);
  RUN_TEST(test_an_octet_above_255_is_not_an_address);
  RUN_TEST(test_leading_zeros_are_refused_because_some_parsers_read_octal);
  RUN_TEST(test_a_malformed_ipv4_is_not_lan);
  RUN_TEST(test_a_lan_address_inside_a_public_name_is_not_lan);
  RUN_TEST(test_a_name_that_ends_in_dot_local_is_lan);
  RUN_TEST(test_dot_local_is_case_insensitive);
  RUN_TEST(test_other_names_are_not_lan);
  RUN_TEST(test_dot_local_alone_or_with_an_empty_label_is_not_lan);
  RUN_TEST(test_a_trailing_dot_is_not_lan);
  RUN_TEST(test_odd_characters_in_a_local_name_are_not_lan);
  RUN_TEST(test_empty_and_null_are_not_lan);
  RUN_TEST(test_a_300_character_name_is_not_lan_and_does_not_crash);
  RUN_TEST(test_a_name_of_the_longest_allowed_size_is_lan);
  RUN_TEST(test_tls_to_a_hosted_broker_is_ok);
  RUN_TEST(test_tls_to_a_lan_broker_is_ok);
  RUN_TEST(test_plain_mqtt_to_a_lan_broker_is_ok);
  RUN_TEST(test_plain_mqtt_to_a_host_that_is_not_lan_is_refused);
  RUN_TEST(test_port_zero_is_refused_with_and_without_tls);
  RUN_TEST(test_a_custom_ca_without_tls_is_refused);
  RUN_TEST(test_a_custom_ca_with_tls_is_ok);
  RUN_TEST(test_a_refused_config_never_comes_back_ok_when_several_rules_fail);
  RUN_TEST(test_every_reason_has_a_text_and_ok_is_not_a_reason);
  RUN_TEST(test_the_uri_with_tls_is_mqtts);
  RUN_TEST(test_the_uri_without_tls_is_mqtt);
  RUN_TEST(test_the_uri_takes_the_highest_port);
  RUN_TEST(test_the_uri_fits_exactly_and_one_byte_less_fails);
  RUN_TEST(test_a_host_that_is_too_long_fails);
  RUN_TEST(test_the_uri_with_null_or_empty_arguments_fails);
  return UNITY_END();
}
