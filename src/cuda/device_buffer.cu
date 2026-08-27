#include "rtco/cuda/device_buffer.hpp"

#include <cuda_runtime.h>

#include <utility>

namespace rtco {

DeviceBuffer::DeviceBuffer(std::size_t bytes) : bytes_(bytes) {
  if (bytes_ > 0) {
    cudaMalloc(&ptr_, bytes_);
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

void* DeviceBuffer::data() noexcept {
  return ptr_;
}

const void* DeviceBuffer::data() const noexcept {
  return ptr_;
}

std::size_t DeviceBuffer::size_bytes() const noexcept {
  return bytes_;
}

void DeviceBuffer::release() noexcept {
  if (ptr_ != nullptr) {
    cudaFree(ptr_);
    ptr_ = nullptr;
    bytes_ = 0;
  }
}

} // namespace rtco

