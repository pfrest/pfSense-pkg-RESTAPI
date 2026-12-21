<?php

namespace RESTAPI\Models;

require_once 'RESTAPI/autoloader.inc';

use RESTAPI\Core\Model;
use RESTAPI\Dispatchers\RouterAdvertisementApplyDispatcher;
use RESTAPI\Fields\BooleanField;
use RESTAPI\Fields\IntegerField;
use RESTAPI\Fields\InterfaceField;
use RESTAPI\Fields\StringField;
use RESTAPI\Responses\ValidationError;
use RESTAPI\Validators\HostnameValidator;
use RESTAPI\Validators\IPAddressValidator;
use RESTAPI\Validators\NumericRangeValidator;

/**
 * Defines a Model for the Router Advertisement (radvd) settings of a given interface. These are the settings found
 * on the Services > Router Advertisement page of the webConfigurator. They share the `dhcpdv6/<interface>` config
 * section with the DHCPv6 server, so writes always merge into the existing section. That section only exists once
 * something has been saved for the interface, so settings for a new interface are created with POST.
 */
class RouterAdvertisement extends Model {
    public InterfaceField $interface;
    public StringField $ramode;
    public StringField $rapriority;
    public StringField $rainterface;
    public IntegerField $ravalidlifetime;
    public IntegerField $rapreferredlifetime;
    public IntegerField $raminrtradvinterval;
    public IntegerField $ramaxrtradvinterval;
    public IntegerField $raadvdefaultlifetime;
    public StringField $radnsserver;
    public StringField $radomainsearchlist;
    public BooleanField $radvd_dns;
    public BooleanField $rasamednsasdhcp6;
    public StringField $subnets;

    public function __construct(mixed $id = null, mixed $parent_id = null, mixed $data = [], mixed ...$options) {
        # Define Model attributes
        # The webConfigurator applies Router Advertisement changes as soon as they are saved, so do the same
        $this->always_apply = true;
        $this->config_path = 'dhcpdv6';
        $this->id_type = 'string';
        $this->many = true;
        $this->update_strategy = 'merge';
        $this->verbose_name = 'Router Advertisement';

        # Define Model Fields
        $this->interface = new InterfaceField(
            required: true,
            representation_only: true,
            verbose_name: 'Interface',
            help_text: 'The interface these Router Advertisement settings belong to. Required when creating settings ' .
                'for an interface that has none yet; the object ID is set to this interface.',
        );
        $this->ramode = new StringField(
            default: 'disabled',
            choices: ['disabled', 'router', 'unmanaged', 'managed', 'assist', 'stateless_dhcp'],
            verbose_name: 'Router Mode',
            help_text: 'The operating mode of the Router Advertisement daemon on this interface. `disabled` turns ' .
                'radvd off, `router` advertises this router only, `unmanaged` lets clients use SLAAC, `managed` ' .
                'sends clients to DHCPv6 for addresses, `assist` allows both SLAAC and DHCPv6, and `stateless_dhcp` ' .
                'uses SLAAC for addresses and DHCPv6 for other settings.',
        );
        $this->rapriority = new StringField(
            default: 'medium',
            choices: ['low', 'medium', 'high'],
            verbose_name: 'Router Priority',
            help_text: 'The router priority sent in Router Advertisements.',
        );
        $this->rainterface = new StringField(
            default: '',
            allow_empty: true,
            verbose_name: 'RA Interface',
            help_text: 'The IPv6 virtual IP to send Router Advertisements from (for CARP setups). Leave empty to use ' .
                'the interface itself.',
        );
        $this->ravalidlifetime = new IntegerField(
            default: null,
            allow_null: true,
            validators: [new NumericRangeValidator(minimum: 7200, maximum: 4294967295)],
            verbose_name: 'Default Valid Lifetime',
            help_text: 'The length of time in seconds that the prefix is valid for on-link determination. Leave ' .
                'empty to use the pfSense default (86400).',
        );
        $this->rapreferredlifetime = new IntegerField(
            default: null,
            allow_null: true,
            validators: [new NumericRangeValidator(minimum: 1, maximum: 4294967295)],
            verbose_name: 'Default Preferred Lifetime',
            help_text: 'The length of time in seconds that addresses generated from the prefix via SLAAC remain ' .
                'preferred. Leave empty to use the pfSense default (14400).',
        );
        $this->raminrtradvinterval = new IntegerField(
            default: null,
            allow_null: true,
            validators: [new NumericRangeValidator(minimum: 3, maximum: 1350)],
            verbose_name: 'Minimum RA Interval',
            help_text: 'The minimum time in seconds between unsolicited Router Advertisements. Must be no greater ' .
                'than 0.75 times `ramaxrtradvinterval`. Leave empty to use the pfSense default (200).',
        );
        $this->ramaxrtradvinterval = new IntegerField(
            default: null,
            allow_null: true,
            validators: [new NumericRangeValidator(minimum: 4, maximum: 1800)],
            verbose_name: 'Maximum RA Interval',
            help_text: 'The maximum time in seconds between unsolicited Router Advertisements. Leave empty to use ' .
                'the pfSense default (600).',
        );
        $this->raadvdefaultlifetime = new IntegerField(
            default: null,
            allow_null: true,
            validators: [new NumericRangeValidator(minimum: 1, maximum: 9000)],
            verbose_name: 'Router Lifetime',
            help_text: 'The lifetime in seconds of this router as a default router. Leave empty to use the pfSense ' .
                'default (three times `ramaxrtradvinterval`).',
        );
        $this->radnsserver = new StringField(
            default: [],
            allow_empty: true,
            many: true,
            many_maximum: 4,
            delimiter: null,
            validators: [new IPAddressValidator(allow_ipv4: false, allow_ipv6: true)],
            verbose_name: 'DNS Servers',
            help_text: 'Up to four IPv6 DNS servers to announce in Router Advertisements (RDNSS). Ignored when ' .
                '`rasamednsasdhcp6` is enabled. When empty, pfSense announces this interface itself if the DNS ' .
                'Resolver or Forwarder is enabled.',
        );
        $this->radomainsearchlist = new StringField(
            default: [],
            allow_empty: true,
            many: true,
            delimiter: ';',
            validators: [new HostnameValidator(allow_hostname: true, allow_domain: true, allow_fqdn: true)],
            verbose_name: 'Domain Search List',
            help_text: 'Domains to announce as the DNS search list (DNSSL) in Router Advertisements.',
        );
        $this->radvd_dns = new BooleanField(
            default: true,
            internal_name: 'radvd-dns',
            indicates_true: 'enabled',
            indicates_false: 'disabled',
            verbose_name: 'Provide DNS Configuration',
            help_text: 'Whether DNS servers and the domain search list are announced in Router Advertisements.',
        );
        $this->rasamednsasdhcp6 = new BooleanField(
            default: false,
            verbose_name: 'Use Same DNS Settings as DHCPv6 Server',
            help_text: 'Announce the DNS servers configured for the DHCPv6 server on this interface instead of ' .
                '`radnsserver`.',
        );
        $this->subnets = new StringField(
            default: [],
            allow_empty: true,
            many: true,
            delimiter: null,
            internal_namespace: 'subnets',
            internal_name: 'item',
            verbose_name: 'RA Subnets',
            help_text: 'Additional IPv6 subnets (CIDR) or aliases to advertise. When empty, the interface prefix is ' .
                'advertised.',
        );

        parent::__construct($id, $parent_id, $data, ...$options);
    }

    /**
     * Obtains the interface ID (e.g. `lan`, `opt3`) of this object, which is also its ID.
     * @return string The interface ID.
     */
    private function get_interface_id(): string {
        return $this->id ?? $this->interface->_to_internal($this->interface->value);
    }

    /**
     * Represents the `interface` field from the object ID.
     * @return string The `interface` field value.
     */
    public function from_internal_interface(): string {
        return $this->interface->_from_internal($this->id);
    }

    /**
     * Represents the `radvd_dns` field. pfSense treats a missing `radvd-dns` value as enabled (it only checks for
     * `disabled`), so only an explicit `disabled` is represented as `false`.
     * @return bool The `radvd_dns` field value.
     */
    public function from_internal_radvd_dns(): bool {
        return $this->get_config("dhcpdv6/{$this->id}/radvd-dns", '') !== 'disabled';
    }

    /**
     * Obtains the ID for a new object: the interface it is for.
     * @return string The interface ID associated with the `interface` field value.
     */
    public function get_next_id(): string {
        return $this->interface->_to_internal($this->interface->value) ?: 'unknown';
    }

    /**
     * Provides extra validation for the `ramode` field.
     * @param string $ramode The incoming `ramode` field value to validate.
     * @return string The validated `ramode` field value to be assigned.
     * @throws ValidationError When RA is enabled on an interface without IPv6 (static or track6).
     */
    public function validate_ramode(string $ramode): string {
        $if = $this->get_interface_id();
        if ($ramode !== 'disabled' and $this->get_config("interfaces/$if/ipaddrv6", 'none') === 'none') {
            throw new ValidationError(
                message: 'Router Advertisements can only be enabled on interfaces configured with static IPv6 or ' .
                    'Track Interface.',
                response_id: 'ROUTER_ADVERTISEMENT_INTERFACE_HAS_NO_IPV6',
            );
        }
        return $ramode;
    }

    /**
     * Provides extra validation for the `subnets` field.
     * @param string $subnet The incoming `subnets` entry to validate.
     * @return string The validated `subnets` entry to be assigned.
     * @throws ValidationError When the entry is neither an IPv6 subnet in CIDR notation nor an existing alias.
     */
    public function validate_subnets(string $subnet): string {
        if (is_alias($subnet)) {
            return $subnet;
        }
        [$address, $bits] = array_pad(explode('/', $subnet, 2), 2, '128');
        if (!is_ipaddrv6($address) or !is_numericint($bits) or (int) $bits > 128) {
            throw new ValidationError(
                message: "Router Advertisement subnet `$subnet` must be an IPv6 subnet in CIDR notation or an alias.",
                response_id: 'ROUTER_ADVERTISEMENT_INVALID_SUBNET',
            );
        }
        return "$address/$bits";
    }

    /**
     * Cross-field validation matching the webConfigurator's checks.
     * @throws ValidationError When the interval or lifetime combination is invalid.
     */
    public function validate_extra(): void {
        $min = $this->raminrtradvinterval->value;
        $max = $this->ramaxrtradvinterval->value;
        if ($min !== null and $max !== null and $min > 0.75 * $max) {
            throw new ValidationError(
                message: '`raminrtradvinterval` must be no greater than 0.75 * `ramaxrtradvinterval`.',
                response_id: 'ROUTER_ADVERTISEMENT_MIN_INTERVAL_TOO_HIGH',
            );
        }
        $valid = $this->ravalidlifetime->value;
        $preferred = $this->rapreferredlifetime->value;
        if (
            $valid !== null and $preferred !== null and $valid < $preferred or
            $valid !== null and $preferred === null and $valid < 14400 or
            $valid === null and $preferred !== null and $preferred > 86400
        ) {
            throw new ValidationError(
                message: '`ravalidlifetime` must be greater than `rapreferredlifetime`.',
                response_id: 'ROUTER_ADVERTISEMENT_VALID_LIFETIME_TOO_LOW',
            );
        }
    }

    /**
     * Converts this object to its config form. pfSense expects `subnets` to be absent when there are no extra
     * subnets (as the webConfigurator saves it); an empty value breaks radvd's configuration.
     * @return array|string The internal value suitable for writing to the pfSense configuration.
     */
    public function to_internal(): array|string {
        $internal = parent::to_internal();
        if (empty($this->subnets->value)) {
            unset($internal['subnets']);
        }
        return $internal;
    }

    /**
     * Merges this object into its config section, removing `subnets` when there are no extra subnets.
     * @param string $path The config path of this object.
     */
    public function merge_config(string $path): void {
        parent::merge_config($path);
        if (empty($this->subnets->value)) {
            $this->del_config("$path/subnets");
        }
    }

    /**
     * Applies the Router Advertisement changes by regenerating and restarting radvd.
     */
    public function apply(): void {
        (new RouterAdvertisementApplyDispatcher(async: $this->async))->spawn_process();
    }
}
