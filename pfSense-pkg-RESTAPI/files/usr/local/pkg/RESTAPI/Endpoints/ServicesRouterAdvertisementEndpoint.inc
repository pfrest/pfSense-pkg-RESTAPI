<?php

namespace RESTAPI\Endpoints;

require_once 'RESTAPI/autoloader.inc';

use RESTAPI\Core\Endpoint;

/**
 * Defines an Endpoint for interacting with a singular RouterAdvertisement Model object at
 * /api/v2/services/router_advertisement.
 */
class ServicesRouterAdvertisementEndpoint extends Endpoint {
    public function __construct() {
        # Set Endpoint attributes
        $this->url = '/api/v2/services/router_advertisement';
        $this->model_name = 'RouterAdvertisement';
        $this->request_method_options = ['GET', 'POST', 'PATCH'];
        $this->post_help_text = 'Creates Router Advertisement settings for an `interface` that has none yet.';
        $this->patch_help_text =
            'Updates the Router Advertisement settings of the interface given by `id` (e.g. ' . '`lan`, `opt3`).';

        # Construct the parent Endpoint object
        parent::__construct();
    }
}
