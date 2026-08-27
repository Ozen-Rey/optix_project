#include "rtco/cuda/device_buffer.hpp"

#include <cuda_runtime.h>

#include "rtco/cuda/cuda_error.hpp"

#include <utility>

namespace rtco {

DeviceBuffer::DeviceBuffer(std::size_t bytes) {
  if (bytes > 0) {
    RTCO_CUDA_CHECK(cudaMalloc(&ptr_, bytes));
    bytes_ = bytes;
  }
}

DeviceBuffer::~DeviceBuffer() {
  release();
}

DeviceBuffer::DeviceBuffer(DeviceBuffer&& other) noexcept
    : ptr_(std::exchange(other.ptr_, nullptr)), bytes_(std::exchange(other.bytes_, 0)) {}

DeviceBuffer& DeviceBuffer::operator=(DeviceBuffer&& other) noexcept {
  if (this != &other) {
    release();
    ptr_ = std::exchange(other.ptr_, nullptr);
    bytes_ = std::exchange(other.bytes_, 0);
  }
  return *this;
}

void DeviceBuffer::reserve(std::size_t bytes) {
  if (bytes <= bytes_) {
    return;
  }

  DeviceBuffer replacement(bytes);
  release();
  ptr_ = std::exchange(replacement.ptr_, nullptr);
  bytes_ = std::exchange(replacement.bytes_, 0);
}

void DeviceBuffer::reset() noexcept {
  release();
}

void* DeviceBuffer::data() noexcept {
  return ptr_;
}

const void* DeviceBuffer::data() const noexcept {
  return ptr_;
}

std::size_t DeviceBuffer::size_bytes() const noexcept {
  return bytes_;
}

bool DeviceBuffer::empty() const noexcept {
  return ptr_ == nullptr || bytes_ == 0U;
}

void DeviceBuffer::release() noexcept {
  if (ptr_ != nullptr) {
    (void)cudaFree(ptr_);
    ptr_ = nullptr;
    bytes_ = 0;
  }
}

} // namespace rtco
