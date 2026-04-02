#include "glproc.hpp"
#include "image.hpp"
#include "os.hpp"
#include "os_string.hpp"
#include "trace_writer_local.hpp"

#include <thread>
#include <vector>
#include <memory>
#include <string>
#include <stdlib.h>
#ifdef _WIN32
#include <process.h>
#define _exit _exit
#else
#include <unistd.h>
#endif

extern "C" void gltrace_grabFrameImage() {
    fprintf(stderr, "apitrace: grabbing frame %u\n", trace::currentFrame);
    if (!_glGetIntegerv || !_glReadPixels) {
        fprintf(stderr, "apitrace: error: _glGetIntegerv or _glReadPixels is NULL\n");
        return;
    }

    GLint viewport[4] = {0, 0, 0, 0};
    _glGetIntegerv(GL_VIEWPORT, viewport);
    
    int width = viewport[2];
    int height = viewport[3];

    fprintf(stderr, "apitrace: frame size %dx%d\n", width, height);

    if (width <= 0 || height <= 0) {
        fprintf(stderr, "apitrace: error: invalid frame size\n");
        return;
    }

    // Capture the frame buffer
    auto pixels = std::make_shared<std::vector<unsigned char>>(width * height * 4);
    _glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels->data());

    unsigned frame = trace::currentFrame;
    os::String processName = os::getProcessName();
    processName.trimDirectory();
    
    const char *dir = getenv("TRACE_FRAME_IMAGES_DIR");
    os::String prefix = dir ? os::String(dir) : os::getCurrentDir();
    
    os::String baseName = os::String::format("%s_frame_%04u.bmp", processName.str(), frame);
    os::String filename = prefix;
    filename.join(baseName);
    
    std::string fileStr(filename.str());

    fprintf(stderr, "apitrace: saving to %s\n", fileStr.c_str());

    // Write image asynchronously
    std::thread([width, height, pixels, fileStr, frame]() {
        // Assume bottom-to-top (OpenGL default)
        image::Image img(width, height, 4, true);
        memcpy(img.pixels, pixels->data(), img.sizeInBytes());
        if (img.writeBMP(fileStr.c_str())) {
            fprintf(stderr, "apitrace: frame %s saved\n", fileStr.c_str());
        } else {
            fprintf(stderr, "apitrace: error: failed to save frame %s\n", fileStr.c_str());
        }

        if (trace::isLastGrabFrame(frame)) {
            fprintf(stderr, "apitrace: last frame %u grabbed, exiting...\n", frame);
            _exit(0);
        }
    }).detach();
}
