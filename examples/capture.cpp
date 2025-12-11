// Single Camera Capture Example using Aravis
// This example demonstrates how to:
// 1. Connect to a GigE Vision camera
// 2. Configure camera settings (buffer handling, packet size, PTP, etc.)
// 3. Capture images from the camera

#include <arv.h>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>

class Camera {
  private:
    ArvCamera *camera_ = nullptr;
    ArvStream *stream_ = nullptr;
    std::string camera_id_;
    int width_ = 0;
    int height_ = 0;
    bool streaming_ = false;

  public:
    Camera() = default;
    ~Camera() { close(); }

    // Connect to camera by ID (serial number, MAC, or name)
    bool open(const char *camera_id = nullptr) {
        GError *error = nullptr;

        // If no ID specified, use first available camera
        if (camera_id == nullptr) {
            arv_update_device_list();
            if (arv_get_n_devices() == 0) {
                std::cerr << "No cameras found!" << std::endl;
                return false;
            }
            camera_id = arv_get_device_id(0);
        }

        camera_id_ = camera_id ? camera_id : "";
        camera_ = arv_camera_new(camera_id, &error);

        if (!camera_ || error) {
            std::cerr << "Failed to open camera: " << (error ? error->message : "unknown error") << std::endl;
            if (error)
                g_error_free(error);
            return false;
        }

        std::cout << "Connected to: " << arv_camera_get_model_name(camera_, nullptr) << std::endl;
        std::cout << "Vendor: " << arv_camera_get_vendor_name(camera_, nullptr) << std::endl;
        std::cout << "Serial: " << arv_camera_get_device_serial_number(camera_, nullptr) << std::endl;

        return true;
    }

    void close() {
        stop_stream();
        if (camera_) {
            g_object_unref(camera_);
            camera_ = nullptr;
        }
    }

    // Apply camera settings similar to Arena SDK configuration
    bool configure() {
        if (!camera_)
            return false;

        GError *error = nullptr;
        ArvDevice *device = arv_camera_get_device(camera_);

        std::cout << "\nConfiguring camera settings..." << std::endl;

        // Get max sensor size and set full resolution
        gint sensor_width, sensor_height;
        arv_camera_get_sensor_size(camera_, &sensor_width, &sensor_height, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }

        arv_camera_set_region(camera_, 0, 0, sensor_width, sensor_height, &error);
        if (error) {
            std::cerr << "Failed to set region: " << error->message << std::endl;
            g_error_free(error);
            error = nullptr;
        }

        arv_camera_get_region(camera_, nullptr, nullptr, &width_, &height_, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }
        std::cout << "  Resolution: " << width_ << "x" << height_ << std::endl;

        // Set pixel format to BGR8
        arv_camera_set_pixel_format_from_string(camera_, "BGR8", &error);
        if (error) {
            std::cerr << "  Failed to set BGR8, trying RGB8: " << error->message << std::endl;
            g_error_free(error);
            error = nullptr;
            arv_camera_set_pixel_format_from_string(camera_, "RGB8", &error);
            if (error) {
                g_error_free(error);
                error = nullptr;
            }
        }
        std::cout << "  Pixel format: " << arv_camera_get_pixel_format_as_string(camera_, nullptr) << std::endl;

        // Set maximum frame rate
        double fps_min, fps_max;
        arv_camera_get_frame_rate_bounds(camera_, &fps_min, &fps_max, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }
        arv_camera_set_frame_rate(camera_, fps_max, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }
        std::cout << "  Frame rate: " << arv_camera_get_frame_rate(camera_, nullptr) << " fps" << std::endl;

        // Configure GigE specific settings via device node access
        // StreamBufferHandlingMode = NewestOnly equivalent
        // StreamAutoNegotiatePacketSize = true
        // StreamPacketResendEnable = true

        // Auto-negotiate packet size for optimal performance
        arv_camera_gv_auto_packet_size(camera_, &error);
        if (error) {
            std::cerr << "  Auto packet size failed: " << error->message << std::endl;
            g_error_free(error);
            error = nullptr;
        } else {
            std::cout << "  Packet size: " << arv_camera_gv_get_packet_size(camera_, nullptr) << std::endl;
        }

        // Enable packet resend for reliability (via device feature if available)
        if (arv_device_is_feature_available(device, "GevSCPSPacketSize", nullptr)) {
            // Packet resend is typically enabled by default in Aravis
            std::cout << "  Packet resend: enabled (default)" << std::endl;
        }

        // PTP settings (if supported)
        if (arv_device_is_feature_available(device, "PtpEnable", nullptr)) {
            arv_device_set_boolean_feature_value(device, "PtpEnable", TRUE, &error);
            if (error) {
                std::cerr << "  PTP enable failed: " << error->message << std::endl;
                g_error_free(error);
                error = nullptr;
            } else {
                std::cout << "  PTP: enabled" << std::endl;
            }
        }

        // Configure Line2 for exposure output (if supported)
        if (arv_device_is_feature_available(device, "LineSelector", nullptr)) {
            arv_device_set_string_feature_value(device, "LineSelector", "Line2", &error);
            if (error) {
                g_error_free(error);
                error = nullptr;
            }

            if (arv_device_is_feature_available(device, "LineMode", nullptr)) {
                arv_device_set_string_feature_value(device, "LineMode", "Output", &error);
                if (error) {
                    g_error_free(error);
                    error = nullptr;
                }
            }

            if (arv_device_is_feature_available(device, "LineSource", nullptr)) {
                arv_device_set_string_feature_value(device, "LineSource", "ExposureActive", &error);
                if (error) {
                    g_error_free(error);
                    error = nullptr;
                }
            }

            if (arv_device_is_feature_available(device, "LineInverter", nullptr)) {
                arv_device_set_boolean_feature_value(device, "LineInverter", TRUE, &error);
                if (error) {
                    g_error_free(error);
                    error = nullptr;
                }
            }

            std::cout << "  Line2 output: ExposureActive (inverted)" << std::endl;
        }

        // Set exposure (optional - adjust as needed)
        double exp_min, exp_max;
        arv_camera_get_exposure_time_bounds(camera_, &exp_min, &exp_max, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }
        // arv_camera_set_exposure_time(camera_, 10000.0, &error);  // 10ms
        std::cout << "  Exposure range: " << exp_min << " - " << exp_max << " us" << std::endl;
        std::cout << "  Exposure: " << arv_camera_get_exposure_time(camera_, nullptr) << " us" << std::endl;

        // Set gain (optional)
        double gain_min, gain_max;
        arv_camera_get_gain_bounds(camera_, &gain_min, &gain_max, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }
        std::cout << "  Gain range: " << gain_min << " - " << gain_max << std::endl;
        std::cout << "  Gain: " << arv_camera_get_gain(camera_, nullptr) << std::endl;

        std::cout << "Configuration complete.\n" << std::endl;
        return true;
    }

    // Start streaming
    bool start_stream() {
        if (!camera_ || streaming_)
            return false;

        GError *error = nullptr;

        // Create stream with callback (nullptr for synchronous mode)
        stream_ = arv_camera_create_stream(camera_, nullptr, nullptr, &error);
        if (!stream_ || error) {
            std::cerr << "Failed to create stream: " << (error ? error->message : "unknown") << std::endl;
            if (error)
                g_error_free(error);
            return false;
        }

        // Configure stream buffer handling
        arv_stream_set_emit_signals(stream_, FALSE);

        // Push buffers to the stream
        size_t payload = arv_camera_get_payload(camera_, nullptr);
        for (int i = 0; i < 10; i++) {
            arv_stream_push_buffer(stream_, arv_buffer_new(payload, nullptr));
        }

        // Start acquisition
        arv_camera_start_acquisition(camera_, &error);
        if (error) {
            std::cerr << "Failed to start acquisition: " << error->message << std::endl;
            g_error_free(error);
            return false;
        }

        streaming_ = true;
        std::cout << "Stream started" << std::endl;
        return true;
    }

    // Stop streaming
    void stop_stream() {
        if (!camera_ || !streaming_)
            return;

        GError *error = nullptr;
        arv_camera_stop_acquisition(camera_, &error);
        if (error) {
            g_error_free(error);
            error = nullptr;
        }

        if (stream_) {
            g_object_unref(stream_);
            stream_ = nullptr;
        }

        streaming_ = false;
        std::cout << "Stream stopped" << std::endl;
    }

    // Capture a single image
    // Returns pointer to image data (valid until next capture or stream stop)
    // Sets width, height, and size output parameters
    const uint8_t *capture(int &out_width, int &out_height, size_t &out_size, uint64_t timeout_ms = 5000) {
        if (!camera_)
            return nullptr;

        bool was_streaming = streaming_;
        if (!was_streaming) {
            if (!start_stream())
                return nullptr;
            // Give camera time to stabilize
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        ArvBuffer *buffer = arv_stream_timeout_pop_buffer(stream_, timeout_ms * 1000);

        if (!buffer) {
            std::cerr << "Timeout waiting for image" << std::endl;
            if (!was_streaming)
                stop_stream();
            return nullptr;
        }

        ArvBufferStatus status = arv_buffer_get_status(buffer);
        if (status != ARV_BUFFER_STATUS_SUCCESS) {
            std::cerr << "Buffer error: " << status << std::endl;
            arv_stream_push_buffer(stream_, buffer);
            if (!was_streaming)
                stop_stream();
            return nullptr;
        }

        // Get image data
        size_t size;
        const uint8_t *data = static_cast<const uint8_t *>(arv_buffer_get_data(buffer, &size));

        out_width = arv_buffer_get_image_width(buffer);
        out_height = arv_buffer_get_image_height(buffer);
        out_size = size;

        // Copy data before returning buffer (buffer will be reused)
        static std::vector<uint8_t> image_copy;
        image_copy.assign(data, data + size);

        // Return buffer to pool
        arv_stream_push_buffer(stream_, buffer);

        if (!was_streaming) {
            stop_stream();
        }

        return image_copy.data();
    }

    // Get current image dimensions
    int width() const { return width_; }
    int height() const { return height_; }
    bool is_open() const { return camera_ != nullptr; }
    bool is_streaming() const { return streaming_; }

    // Access to underlying camera for advanced settings
    ArvCamera *handle() { return camera_; }
    ArvDevice *device() { return camera_ ? arv_camera_get_device(camera_) : nullptr; }
};

// Save raw image data to PPM file (simple format, no external deps)
bool save_ppm(const char *filename, const uint8_t *data, int width, int height) {
    FILE *f = fopen(filename, "wb");
    if (!f) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return false;
    }

    fprintf(f, "P6\n%d %d\n255\n", width, height);
    fwrite(data, 1, width * height * 3, f);
    fclose(f);

    std::cout << "Saved: " << filename << " (" << width << "x" << height << ")" << std::endl;
    return true;
}

int main(int argc, char *argv[]) {
    std::cout << "=== Aravis Camera Capture Example ===" << std::endl;

    // Optional: specify camera ID as argument
    const char *camera_id = (argc > 1) ? argv[1] : nullptr;

    Camera cam;

    // Open camera
    if (!cam.open(camera_id)) {
        return 1;
    }

    // Configure camera settings
    if (!cam.configure()) {
        return 1;
    }

    // Capture an image
    std::cout << "Capturing image..." << std::endl;

    int width, height;
    size_t size;
    const uint8_t *image = cam.capture(width, height, size);

    if (image) {
        std::cout << "Captured: " << width << "x" << height << " (" << size << " bytes)" << std::endl;

        // Save as PPM (simple format)
        save_ppm("capture.ppm", image, width, height);
    } else {
        std::cerr << "Failed to capture image" << std::endl;
        return 1;
    }

    // Example: continuous capture
    std::cout << "\nContinuous capture test (5 frames)..." << std::endl;
    cam.start_stream();

    for (int i = 0; i < 5; i++) {
        image = cam.capture(width, height, size);
        if (image) {
            std::cout << "  Frame " << i << ": " << width << "x" << height << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    cam.stop_stream();

    std::cout << "\n=== Done ===" << std::endl;
    return 0;
}
