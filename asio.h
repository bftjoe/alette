/* Copyright 2026 Joseph Huang
This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, version 3.

This file provides the small asynchronous stdin subset used by alette.
It intentionally does not implement a general-purpose Asio library. */
#pragma once

#include <cstddef>
#include <cerrno>
#include <functional>
#include <string>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define ASIO_HAS_STDIN
#elif defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#define ASIO_HAS_STDIN
#endif

namespace asio {

class error_code {
public:
    error_code() = default;
    explicit error_code(int value_) : value(value_) { }

    operator bool() const { return value != 0; }

private:
    int value = 0;
};

class streambuf {
public:
    void append(const char *data, size_t size) {
        buffer.append(data, size);
    }

    bool hasLine() const {
        return buffer.find('\n') != std::string::npos;
    }

    std::string extractLine() {
        const size_t newline = buffer.find('\n');
        std::string line = buffer.substr(0, newline);

        if (newline == std::string::npos)
            buffer.clear();
        else
            buffer.erase(0, newline + 1);

        return line;
    }

private:
    std::string buffer;
};

class io_context {
public:
    using operation = std::function<void()>;

    void add(operation op) {
        pending = std::move(op);
    }

    void run() {
        while (!stopped && pending)
            pending();
    }

    void stop() {
        stopped = true;
    }

private:
    operation pending;
    bool stopped = false;
};

template<class Stream, class Handler>
void async_read_until(Stream &stream, streambuf &buffer, char delimiter,
                      Handler handler) {
    stream.context().add([&stream, &buffer, delimiter,
                          handler = std::move(handler)]() mutable {
        error_code ec;
        size_t bytes = 0;
        stream.read_available(buffer, ec, bytes);

        if (buffer.hasLine())
            handler(error_code(), bytes);
        else if (ec)
            handler(ec, bytes);
    });
}

#if defined(_WIN32)
namespace windows {

class stream_handle {
public:
    explicit stream_handle(io_context &context_) : context_(context_) { }

    ~stream_handle() = default;

    void assign(error_code &ec) {
        const HANDLE handle_ = GetStdHandle(STD_INPUT_HANDLE);

        if (handle_ == INVALID_HANDLE_VALUE || handle_ == nullptr ||
            GetFileType(handle_) == FILE_TYPE_UNKNOWN) {
            ec = error_code(1);
            return;
        }

        handle = handle_;
    }

    void cancel(error_code &) { }

    io_context &context() { return context_; }

    void read_available(streambuf &buffer, error_code &ec, size_t &bytes) {
        if (handle == INVALID_HANDLE_VALUE || handle == nullptr) {
            ec = error_code(1);
            return;
        }

        const DWORD wait = WaitForSingleObject(handle, 1);

        if (wait == WAIT_TIMEOUT)
            return;
        if (wait != WAIT_OBJECT_0) {
            ec = error_code(static_cast<int>(GetLastError()));
            return;
        }

        char chunk[4096];
        DWORD count = 0;

        if (!ReadFile(handle, chunk, sizeof(chunk), &count, nullptr)) {
            ec = error_code(static_cast<int>(GetLastError()));
            return;
        }

        if (count == 0) {
            ec = error_code(1);
            return;
        }

        buffer.append(chunk, count);
        bytes = count;
    }

private:
    io_context &context_;
    HANDLE handle = INVALID_HANDLE_VALUE;
};

} /* namespace windows */
#elif defined(__unix__) || defined(__APPLE__)
namespace posix {

class stream_descriptor {
public:
    explicit stream_descriptor(io_context &context_) : context_(context_) { }

    ~stream_descriptor() {
        if (assigned)
            fcntl(fd, F_SETFL, originalFlags);
    }

    void assign(error_code &ec) {
        const int fd_ = STDIN_FILENO;
        const int flags = fcntl(fd_, F_GETFL);

        if (flags == -1 || fcntl(fd_, F_SETFL, flags | O_NONBLOCK) == -1) {
            ec = error_code(1);
            return;
        }

        fd = fd_;
        originalFlags = flags;
        assigned = true;
    }

    void cancel(error_code &) { }

    io_context &context() { return context_; }

    void read_available(streambuf &buffer, error_code &ec, size_t &bytes) {
        pollfd descriptor{fd, POLLIN, 0};

        const int ready = poll(&descriptor, 1, 1);

        if (ready < 0) {
            ec = error_code(errno);
            return;
        }
        if (ready == 0)
            return;

        char chunk[4096];
        ssize_t count;

        do {
            count = read(fd, chunk, sizeof(chunk));
        } while (count == -1 && errno == EINTR);

        if (count > 0) {
            buffer.append(chunk, static_cast<size_t>(count));
            bytes = static_cast<size_t>(count);
        } else if (count == 0) {
            ec = error_code(1);
        } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            ec = error_code(errno);
        }
    }

private:
    io_context &context_;
    int fd = -1;
    int originalFlags = 0;
    bool assigned = false;
};

} /* namespace posix */
#endif

#if defined(_WIN32)
using stdin_handle = windows::stream_handle;
#elif defined(__unix__) || defined(__APPLE__)
using stdin_handle = posix::stream_descriptor;
#endif

} /* namespace asio */
