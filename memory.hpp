#pragma once

/*
 * 512 KiB of flash memory: 0x0800 0000 - 0x0807 ffff
 * 96 Kbytes of SRAM:       0x2000 0000 - 0x2001 7fff
 */

#include <vector>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <memory>



class BinFile;

class Flash{
  /*    
   * Even though flash addressing is 0, it starts at 0x08000000,
   */
  
  private:
    static constexpr std::size_t CAPACITY = 524288;

    std::unique_ptr<std::uint8_t[]> mem_ = std::make_unique<std::uint8_t[]>(CAPACITY);
    std::size_t used_size_ = 0;

  public:
    std::uint8_t  read_8bit(std::uint32_t offset);
    std::uint16_t read_16bit(std::uint32_t offset);
    std::uint32_t read_32bit(std::uint32_t offset);

    void load_8bit(std::uint32_t offset, std::uint8_t value);

    std::size_t get_size(void) const;
    void set_size(std::size_t size);

    void print_memory(void) const;

};

class SRAM{
  private:
    static constexpr std::size_t CAPACITY = 96 * 1024;
    std::unique_ptr<std::uint8_t[]> mem_ = std::make_unique<std::uint8_t[]>(CAPACITY);
    std::size_t used_size_ = 0;

  public:
    std::uint8_t read_8bit(std::uint32_t offset);
    std::uint16_t read_16bit(std::uint32_t offset);
    std::uint32_t read_32bit(std::uint32_t offset);
    
    void write_8bit(std::uint32_t offset, std::uint8_t value);
    void write_16bit(std::uint32_t offset, std::uint16_t value);
    void write_32bit(std::uint32_t offset, std::uint32_t value);
    
    //potential increment or decrement 
    void print_memory(void) const;
};


class GPIO{
  public:
    // write and read operations 8-32 bit
    clear
    set
    toggle


    



  private:
    // 
    constexpr std::size_t CAPACITY = 1024;
    std::unique_ptr<std::uint8_t[]> mem_ = std::make_unique<std::uint8_t[]>(CAPACITY);
    std::uint32_t moder_;
    std::uint32_t otyper_;
    std::uint32_t ospeedr_;
    std::uint32_t pupdr_;
    std::uint32_t idr_;
    std::uint32_t odr_;
    std::uint32_t bsrr_;
    std::uint32_t lckr_;
    std::uint32_t afrl_;
    std::uint32_t afrh_;
};



class Memory{
  public:
    explicit Memory(BinFile& binfile);

    std::uint8_t read_8bit(std::uint32_t addr);
    std::uint16_t read_16bit(std::uint32_t addr);
    std::uint32_t read_32bit(std::uint32_t addr);

    void write_8bit(std::uint32_t addr, std::uint8_t value);
    void write_16bit(std::uint32_t addr, std::uint16_t value);
    void write_32bit(std::uint32_t addr, std::uint32_t value);

    void print_memory(std::string region) const;
    std::size_t get_size(std::string region) const;


  private:
    Flash flash_;
    SRAM sram_;
    GPIO gpioa_;
    GPIO gpiob_;


};
  
