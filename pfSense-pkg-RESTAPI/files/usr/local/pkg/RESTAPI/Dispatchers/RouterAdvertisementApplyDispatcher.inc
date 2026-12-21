<?php

namespace RESTAPI\Dispatchers;

require_once 'RESTAPI/autoloader.inc';

use RESTAPI\Core\Dispatcher;

/**
 * Defines a Dispatcher for applying Router Advertisement (radvd) changes.
 */
class RouterAdvertisementApplyDispatcher extends Dispatcher {
    /**
     * Regenerates the radvd configuration and restarts radvd.
     */
    protected function _process(mixed ...$arguments): void {
        services_radvd_configure();
    }
}
