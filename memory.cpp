#include <iostream>
#include <iomanip>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>

#include "memory.hpp"
#include "memory_map.hpp"
#include "bin_file.hpp"

namespace {

namespace FlashMap = MemoryMap::Flash;
namespace SRAMMap = MemoryMap::SRAM;
namespace GPIOMap = MemoryMap::GPIO;

}


bool contains(std::uint32_t addr, std::uint32_t base, std::uint32_t end, std::size_t width){
  return addr >= base && addr <= end && width <= static_cast<std::size_t>(end - addr) + 1;
}

void check_offset(std::size_t offset, std::size_t capacity, std::size_t width){
  if(offset > capacity || width > capacity - offset)
    throw std::out_of_range("Memory access exceeds capacity.");
}

template<typename T>
T read_le(const std::uint8_t* memory, std::size_t capacity, std::uint32_t offset){
  check_offset(offset, capacity, sizeof(T));

  std::uint32_t value = 0;

  for(std::size_t i = 0; i < sizeof(T); i++){
    value |= static_cast<std::uint32_t>(memory[offset + i]) << (i * 8);
  }

  return static_cast<T>(value);
}

template<typename T>
void write_le(std::uint8_t* memory, std::size_t capacity, std::uint32_t offset, T value){
  check_offset(offset, capacity, sizeof(T));

  for(std::size_t i = 0; i < sizeof(T); i++){
    memory[offset + i] = static_cast<std::uint8_t>(value >> (i * 8));
  }
}

void debug_access(const char* operation, const char* region, std::uint32_t addr, std::uint32_t value, int bits){
  std::cout << std::dec << "[MEM] " << operation << " " << bits << "-bit"
            << " | region=" << region
            << " | addr=0x" << std::hex << std::setw(8) << std::setfill('0') << addr
            << " | value=0x" << std::setw(bits / 4) << value
            << std::dec << std::setfill(' ') << '\n';
}

}

/* =========================================================
 * FLASH
 * ========================================================= */

void Flash::print_memory(void) const{
  for(std::size_t i = 0; i < used_size_; i++){
    std::cout << "[FLASH] The byte at 0x" << std::hex << (FlashMap::BASE_ADDR + i)
              << ": 0x" << static_cast<unsigned int>(mem_[i]) << '\n';
  }
  std::cout << std::dec;
}

std::uint8_t Flash::read_8bit(std::uint32_t offset){
  return read_le<std::uint8_t>(mem_.get(), CAPACITY, offset);
}

std::uint16_t Flash::read_16bit(std::uint32_t offset){
  return read_le<std::uint16_t>(mem_.get(), CAPACITY, offset);
}

std::uint32_t Flash::read_32bit(std::uint32_t offset){
  return read_le<std::uint32_t>(mem_.get(), CAPACITY, offset);
}

void Flash::load_8bit(std::uint32_t offset, std::uint8_t value){
  write_le(mem_.get(), CAPACITY, offset, value);
}

std::size_t Flash::get_size(void) const{
  return used_size_;
}

void Flash::set_size(std::size_t size){
  if(size > CAPACITY)
    throw std::out_of_range("Flash image exceeds capacity.");

  used_size_ = size;
}

/* =========================================================
 * SRAM
 * ========================================================= */

void SRAM::print_memory(void) const{
  std::cout << "┌─────────────────────────────┐\n"
            << "│    ADDRESS   │     VALUE    │\n"
            << "├─────────────────────────────┤\n";

  std::uint32_t offset = CAPACITY - sizeof(std::uint32_t);

  for(int i = 0; i < 10; i++){
    const std::uint32_t address = SRAMMap::BASE_ADDR + offset;
    const std::uint32_t value = read_le<std::uint32_t>(mem_.get(), CAPACITY, offset);

    std::cout << "│ 0x" << std::hex << std::setw(8) << std::setfill('0') << address
              <w< "   │ 0x" << std::setw(8) << value << "   │\n";

    offset -= sizeof(std::uint32_t);
  }

  std::cout << "└─────────────────────────────┘\n" << std::dec << std::setfill(' ');
}

std::uint8_t SRAM::read_8bit(std::uint32_t offset){
  return read_le<std::uint8_t>(mem_.get(), CAPACITY, offset);
}

std::uint16_t SRAM::read_16bit(std::uint32_t offset){
  return read_le<std::uint16_t>(mem_.get(), CAPACITY, offset);
}

std::uint32_t SRAM::read_32bit(std::uint32_t offset){
  return read_le<std::uint32_t>(mem_.get(), CAPACITY, offset);
}

void SRAM::write_8bit(std::uint32_t offset, std::uint8_t value){
  write_le(mem_.get(), CAPACITY, offset, value);
}

void SRAM::write_16bit(std::uint32_t offset, std::uint16_t value){
  write_le(mem_.get(), CAPACITY, offset, value);
}

void SRAM::write_32bit(std::uint32_t offset, std::uint32_t value){
  write_le(mem_.get(), CAPACITY, offset, value);
}


/* =========================================================
 * GPIO
 * ========================================================= */
std::uint32_t GPIO::read_32bit(std::uint32_t offset){
  if(offset >= registers_.size() * REGISTER_SIZE)
    throw std::out_of_range("Memory access exceeds register locations.");

  if(offset % REGISTER_SIZE != 0)
    throw std::invalid_argument("Misaligned address.");

  const Register reg = static_cast<Register>(offset / REGISTER_SIZE);
  const std::size_t i = static_cast<std::size_t>(reg);
  std::uint32_t value = 0;
  switch (reg) {
    case Register::MODER:
    case Register::OSPEEDR:
    case Register::PUPDR:
    case Register::AFRL:
    case Register::AFRH:
      value = registers_[i];
      break;
    case Register::OTYPER:
    case Register::IDR:
    case Register::ODR:
      value = registers_[i] & 0xFFFFU;
      break;
    case Register::BSRR:
      break;
    case Register::LCKR:
      //implement soon
      break;
  }

  return value;
}

void GPIO::write_32bit(std::uint32_t offset, std::uint32_t value) {
  if(offset >= registers_.size() * REGISTER_SIZE)
    throw std::out_of_range("Memory access exceeds register locations.");

  if(offset % REGISTER_SIZE != 0)
    throw std::invalid_argument("Misaligned address.");

  const Register reg = static_cast<Register>(offset / REGISTER_SIZE);
  const std::size_t i = static_cast<std::size_t>(reg);
  switch (reg) {
    case Register::MODER:
    case Register::OSPEEDR:
    case Register::PUPDR:
    case Register::AFRL:
    case Register::AFRH:
      registers_[i] = value; 
      break;
    case Register::OTYPER:
    case Register::ODR:
      registers_[i] = value & 0xFFFFU;
      break;
    case Register::BSRR:{
      std::uint16_t clear_mask = static_cast<std::uint16_t>(value >> 16);
      std::uint16_t set_mask = static_cast<std::uint16_t>(value);
      auto& odr = registers_[static_cast<std::size_t>(Register::ODR)];
      odr &= ~clear_mask;
      odr |= set_mask;
      break;
    }
    case Register::IDR:
      break;
    case Register::LCKR:
      //implement soon
      break;
  }

}

/* =========================================================
 * MEMORY BUS
 * ========================================================= */

Memory::Memory(BinFile& binfile){
  const std::uintmax_t size = binfile.get_file_size();
  const std::uint32_t flash_capacity = FlashMap::END_ADDR - FlashMap::BASE_ADDR + 1U;

  if(size > flash_capacity)
    throw std::out_of_range("Binary exceeds flash capacity.");

  std::size_t index = 0;

  while(index < size){
    const int current_byte = binfile.get_byte();

    if(current_byte == EOF)
      break;

    flash_.load_8bit(static_cast<std::uint32_t>(index), static_cast<std::uint8_t>(current_byte));
    index++;
  }

  flash_.set_size(index);

  std::cout << std::dec << "[FLASH] Loaded " << index << " bytes";

  if(index > 0){
    std::cout << " | range=0x" << std::hex << FlashMap::BASE_ADDR
              << "-0x" << (FlashMap::BASE_ADDR + index - 1) << std::dec;
  }

  std::cout << '\n';
}

/* =========================================================
 * MEMORY READ OPERATIONS
 * ========================================================= */

std::uint8_t Memory::read_8bit(std::uint32_t addr){
  std::uint8_t byte = 0;

  if(contains(addr, FlashMap::BASE_ADDR, FlashMap::END_ADDR, 1)){
    byte = flash_.read_8bit(addr - FlashMap::BASE_ADDR);
    debug_access("READ", "FLASH", addr, byte, 8);
  }else if(contains(addr, SRAMMap::BASE_ADDR, SRAMMap::END_ADDR, 1)){
    byte = sram_.read_8bit(addr - SRAMMap::BASE_ADDR);
    debug_access("READ", "SRAM", addr, byte, 8);
  }else{
    throw std::out_of_range("Invalid 8-bit read address.");
  }

  return byte;
}

std::uint16_t Memory::read_16bit(std::uint32_t addr){
  std::uint16_t halfword = 0;

  if(contains(addr, FlashMap::BASE_ADDR, FlashMap::END_ADDR, 2)){
    halfword = flash_.read_16bit(addr - FlashMap::BASE_ADDR);
    debug_access("READ", "FLASH", addr, halfword, 16);
  }else if(contains(addr, SRAMMap::BASE_ADDR, SRAMMap::END_ADDR, 2)){
    halfword = sram_.read_16bit(addr - SRAMMap::BASE_ADDR);
    debug_access("READ", "SRAM", addr, halfword, 16);
  }else{
    throw std::out_of_range("Invalid 16-bit read address.");
  }

  return halfword;
}

std::uint32_t Memory::read_32bit(std::uint32_t addr){
  std::uint32_t fullword = 0;

  /* Minimal flash alias for initial vector-table entries. */
  if(addr == 0U || addr == 4U){
    fullword = flash_.read_32bit(addr);
    debug_access("READ", "FLASH_ALIAS", addr, fullword, 32);
  }else if(contains(addr, FlashMap::BASE_ADDR, FlashMap::END_ADDR, 4)){
    fullword = flash_.read_32bit(addr - FlashMap::BASE_ADDR);
    debug_access("READ", "FLASH", addr, fullword, 32);
  }else if(contains(addr, SRAMMap::BASE_ADDR, SRAMMap::END_ADDR, 4)){
    fullword = sram_.read_32bit(addr - SRAMMap::BASE_ADDR);
    debug_access("READ", "SRAM", addr, fullword, 32);
  }else if(contians(addr, GPIOMap::BASE_ADDR, GPIOMap::END_ADDR, 4)){
    std::uint32_t region_offset = addr - GPIOMap::BASE_ADDR;
    std::uint32_t port_index = offset / 0x400U;
    fullword = gpio_port_[port_index].read_32bit(region_offset % 0x400U);
  }

  else{

    throw std::out_of_range("Invalid 32-bit read address.");
  }

  return fullword;
}

/* =========================================================
 * MEMORY WRITE OPERATIONS
 * ========================================================= */

void Memory::write_8bit(std::uint32_t addr, std::uint8_t value){
  if(contains(addr, SRAMMap::BASE_ADDR, SRAMMap::END_ADDR, 1)){
    sram_.write_8bit(addr - SRAMMap::BASE_ADDR, value);
    debug_access("WRITE", "SRAM", addr, value, 8);
  }else{
    throw std::out_of_range("Invalid 8-bit write address.");
  }
}

void Memory::write_16bit(std::uint32_t addr, std::uint16_t value){
  if(contains(addr, SRAMMap::BASE_ADDR, SRAMMap::END_ADDR, 2)){
    sram_.write_16bit(addr - SRAMMap::BASE_ADDR, value);
    debug_access("WRITE", "SRAM", addr, value, 16);
  }else{
    throw std::out_of_range("Invalid 16-bit write address.");
  }
}

void Memory::write_32bit(std::uint32_t addr, std::uint32_t value){
  if(contains(addr, SRAMMap::BASE_ADDR, SRAMMap::END_ADDR, 4)){
    sram_.write_32bit(addr - SRAMMap::BASE_ADDR, value);
    debug_access("WRITE", "SRAM", addr, value, 32);
  }else if(contains(addr, GPIOMap::BASE_ADDR, GPIOMap::SRAMMap::END_ADDR, 4)){
    std::uint32_t offset = addr - GPIOMap::BASE_ADDR;
    std::uint32_t i = offset / 0x400U;
    gpio_port_[i].write_32bit(offset,)

  }else{

    throw std::out_of_range("Invalid 32-bit write address.");
  }
}

/* =========================================================
 * MEMORY UTILITIES
 * ========================================================= */

std::size_t Memory::get_size(std::string region) const{
  if(region == "FLASH")
    return flash_.get_size();

  return 0;
}

void Memory::print_memory(std::string region) const{
  if(region == "FLASH")
    flash_.print_memory();
  else if(region == "SRAM")
    sram_.print_memory();
}
