// Aravis Camera Enumeration Example
// This example demonstrates how to enumerate GigE Vision and USB3 Vision cameras
// using the Aravis library.

#include <arv.h>
#include <iomanip>
#include <iostream>

int main() {
    std::cout << "=== Aravis Camera Enumeration ===" << std::endl;
    std::cout << "Aravis version: " << arv_get_major_version() << "." << arv_get_minor_version() << "."
              << arv_get_micro_version() << std::endl;

    // Update the device list (sends discovery packets)
    std::cout << "\nDiscovering cameras..." << std::endl;
    arv_update_device_list();

    // Get number of devices found
    unsigned int num_devices = arv_get_n_devices();
    std::cout << "Found " << num_devices << " device(s)\n" << std::endl;

    if (num_devices == 0) {
        std::cout << "No cameras found. Make sure:" << std::endl;
        std::cout << "  - Camera is connected and powered on" << std::endl;
        std::cout << "  - Network interface is configured correctly" << std::endl;
        std::cout << "  - For GigE: camera and host are on same subnet" << std::endl;
        return 0;
    }

    // Enumerate all devices
    for (unsigned int i = 0; i < num_devices; i++) {
        std::cout << "----------------------------------------" << std::endl;
        std::cout << "Device " << i << ":" << std::endl;

        const char *device_id = arv_get_device_id(i);
        const char *physical_id = arv_get_device_physical_id(i);
        const char *vendor = arv_get_device_vendor(i);
        const char *model = arv_get_device_model(i);
        const char *serial = arv_get_device_serial_nbr(i);
        const char *protocol = arv_get_device_protocol(i);

        std::cout << "  ID:          " << (device_id ? device_id : "N/A") << std::endl;
        std::cout << "  Physical ID: " << (physical_id ? physical_id : "N/A") << std::endl;
        std::cout << "  Vendor:      " << (vendor ? vendor : "N/A") << std::endl;
        std::cout << "  Model:       " << (model ? model : "N/A") << std::endl;
        std::cout << "  Serial:      " << (serial ? serial : "N/A") << std::endl;
        std::cout << "  Protocol:    " << (protocol ? protocol : "N/A") << std::endl;

        // Try to get more info by opening the device briefly
        GError *error = nullptr;
        ArvCamera *camera = arv_camera_new(device_id, &error);

        if (camera && !error) {
            // Get sensor info
            gint width, height;
            arv_camera_get_sensor_size(camera, &width, &height, nullptr);
            std::cout << "  Sensor:      " << width << " x " << height << std::endl;

            // Get pixel format
            const char *pixel_format = arv_camera_get_pixel_format_as_string(camera, nullptr);
            if (pixel_format) {
                std::cout << "  Pixel Fmt:   " << pixel_format << std::endl;
            }

            // Get current region
            gint x, y, w, h;
            arv_camera_get_region(camera, &x, &y, &w, &h, nullptr);
            std::cout << "  Region:      " << w << "x" << h << " @ (" << x << "," << y << ")" << std::endl;

            // Get frame rate bounds
            double fps_min, fps_max;
            arv_camera_get_frame_rate_bounds(camera, &fps_min, &fps_max, nullptr);
            std::cout << "  FPS range:   " << std::fixed << std::setprecision(1) << fps_min << " - " << fps_max
                      << std::endl;

            g_object_unref(camera);
        } else {
            if (error) {
                std::cerr << "  Error opening: " << error->message << std::endl;
                g_error_free(error);
            }
        }
    }

    std::cout << "\n=== Done ===" << std::endl;
    return 0;
}
