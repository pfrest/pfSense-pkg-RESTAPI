<?php

namespace RESTAPI\Tests;

use RESTAPI\Core\Model;
use RESTAPI\Core\TestCase;
use RESTAPI\Models\RouterAdvertisement;

class APIModelsRouterAdvertisementTestCase extends TestCase {
    /**
     * Gives the `lan` interface a static IPv6 address (in config and on the interface) and an (empty) RA settings
     * section, so Router Advertisements can be enabled on it.
     */
    private function set_lan_static_ipv6(): void {
        Model::set_config('interfaces/lan/ipaddrv6', '2001:db8:4::1');
        Model::set_config('interfaces/lan/subnetv6', '64');
        Model::del_config('interfaces/lan/track6-interface');
        Model::del_config('interfaces/lan/track6-prefix-id');
        Model::set_config('dhcpdv6/lan/ramode', 'disabled');
        # Use a static IPv4 test address if `lan` uses DHCP, so applying it does not wait for a lease
        if (!is_ipaddrv4(Model::get_config('interfaces/lan/ipaddr', ''))) {
            Model::set_config('interfaces/lan/ipaddr', '192.0.2.1');
            Model::set_config('interfaces/lan/subnet', '24');
        }
        # radvd only serves interfaces that really have an IPv6 address, so apply it to the interface too
        interface_configure('lan', true);
    }

    /**
     * Ensures Router Advertisements cannot be enabled on an interface without IPv6.
     */
    public function test_cannot_enable_on_interface_without_ipv6(): void {
        $this->assert_throws_response(
            response_id: 'ROUTER_ADVERTISEMENT_INTERFACE_HAS_NO_IPV6',
            code: 400,
            callable: function (): void {
                Model::set_config('interfaces/lan/ipaddrv6', 'none');
                Model::set_config('dhcpdv6/lan/ramode', 'disabled');
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->validate_ramode(ramode: 'unmanaged');
            },
        );
    }

    /**
     * Ensures `ramode` can always be set to `disabled`, even without IPv6.
     */
    public function test_can_disable_on_interface_without_ipv6(): void {
        $this->assert_does_not_throw(
            callable: function (): void {
                Model::set_config('interfaces/lan/ipaddrv6', 'none');
                Model::set_config('dhcpdv6/lan/ramode', 'disabled');
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->validate_ramode(ramode: 'disabled');
            },
        );
    }

    /**
     * Ensures only IPv6 addresses are accepted as RA DNS servers, and at most four of them.
     */
    public function test_radnsserver_validation(): void {
        $this->set_lan_static_ipv6();
        $this->assert_throws_response(
            response_id: 'IP_ADDRESS_VALIDATOR_FAILED',
            code: 400,
            callable: function (): void {
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->radnsserver->value = ['192.0.2.53'];
                $ra->validate();
            },
        );
        $this->assert_throws_response(
            response_id: 'LENGTH_VALIDATOR_MAXIMUM_CONSTRAINT',
            code: 400,
            callable: function (): void {
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->radnsserver->value = ['2001:db8::1', '2001:db8::2', '2001:db8::3', '2001:db8::4', '2001:db8::5'];
                $ra->validate();
            },
        );
    }

    /**
     * Ensures the minimum RA interval cannot exceed 0.75 times the maximum interval.
     */
    public function test_min_interval_cannot_exceed_three_quarters_of_max(): void {
        $this->set_lan_static_ipv6();
        $this->assert_throws_response(
            response_id: 'ROUTER_ADVERTISEMENT_MIN_INTERVAL_TOO_HIGH',
            code: 400,
            callable: function (): void {
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->raminrtradvinterval->value = 100;
                $ra->ramaxrtradvinterval->value = 120;
                $ra->validate_extra();
            },
        );
    }

    /**
     * Ensures the valid lifetime cannot be lower than the preferred lifetime.
     */
    public function test_valid_lifetime_must_exceed_preferred_lifetime(): void {
        $this->set_lan_static_ipv6();
        $this->assert_throws_response(
            response_id: 'ROUTER_ADVERTISEMENT_VALID_LIFETIME_TOO_LOW',
            code: 400,
            callable: function (): void {
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->ravalidlifetime->value = 7200;
                $ra->rapreferredlifetime->value = 14400;
                $ra->validate_extra();
            },
        );
    }

    /**
     * Ensures RA subnets must be IPv6 CIDRs or aliases.
     */
    public function test_subnets_validation(): void {
        $this->set_lan_static_ipv6();
        $this->assert_throws_response(
            response_id: 'ROUTER_ADVERTISEMENT_INVALID_SUBNET',
            code: 400,
            callable: function (): void {
                $ra = new RouterAdvertisement(id: 'lan', async: false);
                $ra->validate_subnets(subnet: '192.0.2.0/24');
            },
        );
        $ra = new RouterAdvertisement(id: 'lan', async: false);
        $this->assert_equals($ra->validate_subnets(subnet: '2001:db8:5::'), '2001:db8:5::/128');
    }

    /**
     * Ensures updating the RA settings writes the DNS servers into radvd's configuration, and leaves the DHCPv6
     * server settings that share the same config section untouched.
     */
    public function test_update_writes_rdnss_to_radvd_and_keeps_dhcpv6_settings(): void {
        $this->set_lan_static_ipv6();
        Model::set_config('dhcpdv6/lan/range/from', '2001:db8:4::1000');

        $ra = new RouterAdvertisement(id: 'lan', async: false);
        $ra->ramode->value = 'unmanaged';
        $ra->rapriority->value = 'high';
        $ra->radnsserver->value = ['2001:db8:4::53', '2001:db8:4::54'];
        $ra->radomainsearchlist->value = ['example.internal'];
        $ra->update(apply: true);

        # The config holds the new settings and the DHCPv6 server's range is still there
        $this->assert_equals(Model::get_config('dhcpdv6/lan/ramode'), 'unmanaged');
        $this->assert_equals(Model::get_config('dhcpdv6/lan/radnsserver'), ['2001:db8:4::53', '2001:db8:4::54']);
        $this->assert_equals(Model::get_config('dhcpdv6/lan/range/from'), '2001:db8:4::1000');

        # radvd's generated configuration announces the DNS servers and search list
        $radvd_conf = file_get_contents('/var/etc/radvd.conf');
        $this->assert_str_contains($radvd_conf, 'RDNSS 2001:db8:4::53 2001:db8:4::54');
        # pfSense puts the system domain first: `DNSSL <system domain> <search list> {`
        $this->assert_str_contains($radvd_conf, ' example.internal {');
        $this->assert_str_contains($radvd_conf, 'AdvDefaultPreference high');

        # Reading the object back gives the same values
        $read = new RouterAdvertisement(id: 'lan');
        $this->assert_equals($read->radnsserver->value, ['2001:db8:4::53', '2001:db8:4::54']);
        $this->assert_is_true($read->radvd_dns->value);
        $this->assert_equals(Model::get_config('dhcpdv6/lan/radvd-dns'), 'enabled');

        # Disable RA again so radvd stops serving the test settings
        $ra->ramode->value = 'disabled';
        $ra->update(apply: true);
    }

    /**
     * Ensures settings can be created for an interface that has no `dhcpdv6` section yet.
     */
    public function test_create_for_interface_without_settings(): void {
        $this->set_lan_static_ipv6();
        Model::del_config('dhcpdv6/lan');

        $ra = new RouterAdvertisement(
            data: ['interface' => 'lan', 'ramode' => 'unmanaged', 'radnsserver' => ['2001:db8:4::53']],
            async: false,
        );
        $ra->create(apply: true);
        $this->assert_equals($ra->id, 'lan');
        $this->assert_equals(Model::get_config('dhcpdv6/lan/ramode'), 'unmanaged');
        $this->assert_str_contains(file_get_contents('/var/etc/radvd.conf'), 'RDNSS 2001:db8:4::53');

        $ra->ramode->value = 'disabled';
        $ra->update(apply: true);
    }

    /**
     * Ensures a missing `radvd-dns` value (as pfSense leaves it until the RA page is saved) is read as enabled, since
     * pfSense itself treats it as enabled.
     */
    public function test_missing_radvd_dns_reads_as_enabled(): void {
        $this->set_lan_static_ipv6();
        Model::del_config('dhcpdv6/lan/radvd-dns');
        $this->assert_is_true((new RouterAdvertisement(id: 'lan'))->radvd_dns->value);
        Model::set_config('dhcpdv6/lan/radvd-dns', 'disabled');
        $this->assert_is_false((new RouterAdvertisement(id: 'lan'))->radvd_dns->value);
    }
}
