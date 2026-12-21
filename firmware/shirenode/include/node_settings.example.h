// SPDX-License-Identifier: Apache-2.0
// ShireNode first-boot settings.
//
// Copy this file to include/node_settings.h and fill in your values.
// node_settings.h is listed in .gitignore, so device tokens and phone
// numbers never reach the public repository. Without it the build uses these
// example values, which are safe placeholders.
//
// After the first boot the settings live in flash and can be changed by SMS
// (see docs/protocol.md), so this file is only needed when provisioning.
#pragma once

#define NODE_DEVICE_ID "SE-N1-0000"          // printed on the station label
#define NODE_SITE_NAME "Demo Pond"           // at most 20 characters, shown in every SMS
#define NODE_ALTITUDE_M 474.0f               // site altitude, for oxygen saturation
#define NODE_ADMIN_PHONE "+265000000000"     // ShireCare technician (admin)
#define NODE_FARMER_PHONE ""                 // optional first farmer contact
#define NODE_FARMER_LANG LANG_NY             // LANG_EN or LANG_NY

#define NODE_APN "internet"                  // check with your mobile network
#define NODE_SERVER_HOST "shireview.example.org"
#define NODE_SERVER_PORT 443
#define NODE_SERVER_HTTPS 1                  // 1 = https, 0 = plain http for a local test server
#define NODE_SERVER_PATH "/api/v1/readings"
#define NODE_DEVICE_TOKEN "replace-with-the-token-from-shireview-add-device"

// Fitted probes: any of SENSOR_DO | SENSOR_TEMP | SENSOR_PH | SENSOR_LEVEL | SENSOR_BATT
#define NODE_SENSORS (SENSOR_DO | SENSOR_TEMP | SENSOR_PH | SENSOR_BATT)
