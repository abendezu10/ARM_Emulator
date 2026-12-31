
/* Since we are going to add FLASH and SRAM, we are going to need to add the memory architecture
 * in order for the instructions like "push" and "ldr/str" to work.
 */

#include <iostream>
#include <bitset>
#include <cstdint>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <sstream>

#include "cpu.hpp"
#include "memory.hpp"

namespace{
  
  void debug_access(std::string asm_instr, std::size_t size){
    std::cout
    << "[CPU]"
    << " DECODE "
    << size
    << "-bit"
    << " | "
    << asm_instr
    << std::endl;
  }

}

Cpu::Cpu(){

  handler_table_.fill(&Cpu::decode_nop);


  this->handler_table_[0b000110] = &Cpu::decode_thumb16_adds_subs_reg_group;
  this->handler_table_[0b000111] = &Cpu::decode_thumb16_adds_subs_reg_group;

  this->handler_table_[0b001000] = &Cpu::decode_thumb16_movs_imm; // 5 opcode bits
  this->handler_table_[0b001001] = &Cpu::decode_thumb16_movs_imm; // 5 opcode bits

  this->handler_table_[0b001100] = &Cpu::decode_thumb16_adds_imm;
  this->handler_table_[0b001101] = &Cpu::decode_thumb16_adds_imm;

  this->handler_table_[0b001110] = &Cpu::decode_thumb16_subs_imm;
  this->handler_table_[0b001111] = &Cpu::decode_thumb16_subs_imm;

  this->handler_table_[0b010000] = &Cpu::decode_thumb16_data_processing_reg;
  this->handler_table_[0b010001] = &Cpu::decode_thumb16_special_data_processing_group;

  this->handler_table_[0b010010] = &Cpu::decode_thumb16_ldr_literal;
  this->handler_table_[0b010011] = &Cpu::decode_thumb16_ldr_literal;

  this->handler_table_[0b011000] = &Cpu::decode_thumb16_str_word_imm;
  this->handler_table_[0b011001] = &Cpu::decode_thumb16_str_word_imm;

  this->handler_table_[0b011010] = &Cpu::decode_thumb16_ldr_word_imm;
  this->handler_table_[0b011011] = &Cpu::decode_thumb16_ldr_word_imm;

  this->handler_table_[0b101010] = &Cpu::decode_thumb16_add_rd_sp_imm;
  this->handler_table_[0b101011] = &Cpu::decode_thumb16_add_rd_sp_imm;

  this->handler_table_[0b101100] = &Cpu::decode_thumb16_sp_add_sub_group;
  this->handler_table_[0b101101] = &Cpu::decode_thumb16_push_misc_group; // 7 opcode bits

  this->handler_table_[0b001010] = &Cpu::decode_thumb16_cmp_imm;
  this->handler_table_[0b001011] = &Cpu::decode_thumb16_cmp_imm;

  this->handler_table_[0b101111] = &Cpu::decode_thumb16_pop_misc_group;

  this->handler_table_[0b000000] = &Cpu::decode_thumb16_logical_shift_left;
  this->handler_table_[0b000001] = &Cpu::decode_thumb16_logical_shift_left;
  
  this->handler_table_[0b000010] = &Cpu::decode_thumb16_logical_shift_right;
  this->handler_table_[0b000011] = &Cpu::decode_thumb16_logical_shift_right;

  this->handler_table_[0b110100] = &Cpu::decode_thumb16_cond_branch_group;
  this->handler_table_[0b110101] = &Cpu::decode_thumb16_cond_branch_group;
  this->handler_table_[0b110110] = &Cpu::decode_thumb16_cond_branch_group;
  this->handler_table_[0b110111] = &Cpu::decode_thumb16_cond_branch_group;

  this->handler_table_[0b111000] = &Cpu::decode_thumb16_uncond_branch; // 5 opcode bits
  this->handler_table_[0b111001] = &Cpu::decode_thumb16_uncond_branch; // 5 opcode bits

  this->handler_table_[0b110010] = &Cpu::decode_thumb16_ldmia; // load multiple 
  this->handler_table_[0b110011] = &Cpu::decode_thumb16_ldmia;

  this->handler_table_[0b011100] = &Cpu::decode_thumb16_str_ldr_group;
  this->handler_table_[0b011101] = &Cpu::decode_thumb16_str_ldr_group;
  this->handler_table_[0b011110] = &Cpu::decode_thumb16_str_ldr_group;
  this->handler_table_[0b011111] = &Cpu::decode_thumb16_str_ldr_group;

  this->handler_table_[0b111100] = &Cpu::decode_thumb32_branch_group;
  this->handler_table_[0b111101] = &Cpu::decode_thumb32_branch_group;

  this->handler_table_[0b111010] = &Cpu::decode_thumb32_load_store_multiple;
}

void Cpu::increment_pc(std::uint8_t instruction_size){
  regs_[static_cast<std::size_t>(Register::PC)] += instruction_size;
}

void Cpu::increment_sp(std::uint8_t bytes){
  regs_[static_cast<std::size_t>(Register::SP)] += bytes;
}

void Cpu::decrement_sp(std::uint8_t bytes){
  regs_[static_cast<std::size_t>(Register::SP)] -= bytes;
}

// A bug here so when it is 32 bit instruction it will overwrite the first [15:0] bits instead of filling the rest
// of the register
void Cpu::fetch16(Memory& memory){
  ir_ = static_cast<std::uint32_t>(memory.read_16bit(regs_[static_cast<std::size_t>(Register::PC)]));
  increment_pc(2);
}

void Cpu::reset(Memory& memory){
  regs_[static_cast<std::size_t>(Register::SP)] = memory.read_32bit(0); // stores first val in vector table to SP
  std::uint32_t reset_hand = memory.read_32bit(4); // retrieves reset_hand & 1

  if(!(reset_hand & 0x1)){
    throw std::runtime_error("thumb state is not on!");
  }
  regs_[static_cast<std::size_t>(Register::PC)] = reset_hand & (~1);
  cpu_state();
}


void Cpu::cycle(Memory& memory){
  
  Cpu::DecodedInstruction decoded_instr{};

  fetch16(memory);
  
  std::uint8_t handler_id = static_cast<std::uint8_t>((ir_ >> 10) & 0x3f);

  if(handler_id >= 0b111010){
    // this is a 32 bit instruction and first it fetches 16 bit then fetches other half word if it has this prefix
    ir_ <<= 16;
    ir_ |= static_cast<std::uint32_t>(memory.read_16bit(regs_[static_cast<std::size_t>(Register::PC)]));
    increment_pc(2);
    // A 32 bit instr is laid out on memory as follow AB CD EF GH, then when fetched into ir_ it needs to be 
    // GH EF CD AB 
  }

  decode_instruction(decoded_instr, handler_id);

  if(decoded_instr.execute == nullptr){
    std::cout << "No Operation; No assigned execution handler!" << std::endl;
    return;
  }
  debug_access(decoded_instr.instr, decoded_instr.size);

  ExecuteHandler execute = decoded_instr.execute;
  (this->*execute)(decoded_instr, memory);

  memory.print_memory("SRAM");
  cpu_state();
}

void Cpu::decode_instruction(DecodedInstruction& decoded, uint8_t handler_id){
  DecodeHandler handler = this->handler_table_[handler_id];
  (this->*handler)(decoded);
}

/* movs rd, imm - thumb 16-bit instruction */
void Cpu::decode_thumb16_movs_imm(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 11) & 0x1f;
  decoded.imm = static_cast<std::int32_t>(ir_ & 0xff);
  decoded.rd = static_cast<Register>((ir_ >> 8) & 0x7);
  decoded.execute = &Cpu::execute_thumb16_movs_imm;
  decoded.size = 16;

  std::ostringstream out;
  out << "movs " << register_names[static_cast<std::size_t>(decoded.rd)] << ", #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
  decoded.instr = out.str();
}

void Cpu::execute_thumb16_movs_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t result = static_cast<std::uint32_t>(decoded.imm);

  write_reg(decoded.rd, result);
  
  set_zero_flag(result == 0U);
  set_negative_flag(SIGN(result) != 0U);
}

void Cpu::decode_thumb16_ldr_literal(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 11) & 0x1f;
  decoded.imm = ir_ & 0xff;
  decoded.rd = static_cast<Register>((ir_ >> 8) & 0x7);
  decoded.execute = &Cpu::execute_thumb16_ldr_literal;
  decoded.size = 16;

  std::ostringstream out;
  out << "ldr " << register_names[static_cast<std::size_t>(decoded.rd)] << ", [PC, #0x" 
      << std::hex << static_cast<unsigned int>(decoded.imm << 2) << "]";
  decoded.instr = out.str();
}

void Cpu::execute_thumb16_ldr_literal(const DecodedInstruction& decoded, Memory& memory){
  uint32_t temp_pc = regs_[static_cast<size_t>(Register::PC)] + 2;
  /* alignment operation */
  temp_pc &= ~0x3U;
  temp_pc += decoded.imm * 4;
  write_reg(decoded.rd, memory.read_32bit(temp_pc));
}


void Cpu::decode_thumb16_str_word_imm(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 11U) & 0x1FU;
  decoded.imm = ((ir_ >> 6U) & 0x1FU) << 2U;
  decoded.rn = static_cast<Register>((ir_ >> 3) & 0x7U);
  decoded.rd = static_cast<Register>(ir_ & 0x7U);
  decoded.execute = &Cpu::execute_thumb16_str_word_imm;
  decoded.size = 16;

  std::ostringstream out;
  out << "str " << register_names[static_cast<std::size_t>(decoded.rd)] << ", [" << register_names[static_cast<std::size_t>(decoded.rn)]
      << ", #0x"<< std::hex << static_cast<unsigned int>(decoded.imm) << "]";
  decoded.instr = out.str();
}

//reg -> memory
void Cpu::execute_thumb16_str_word_imm(const DecodedInstruction& decoded, Memory& memory){
  memory.write_32bit(read_reg(decoded.rn) + static_cast<std::uint32_t>(decoded.imm), read_reg(decoded.rd));
}

void Cpu::decode_thumb16_ldr_word_imm(DecodedInstruction& decoded){
  const std::uint8_t opcode = (ir_ >> 11) & 0x1FU;
  const Register rt = static_cast<Register>((ir_ & 0x7U));
  const Register rn = static_cast<Register>((ir_ >> 3) & 0x7U);
  const std::uint32_t imm = ((ir_ >> 6) & 0x1FU) << 2;
  
  std::ostringstream out;

  decoded.opcode = opcode;
  decoded.rd = rt;
  decoded.rn = rn;
  decoded.imm = imm;
  decoded.execute = &Cpu::execute_thumb16_ldr_word_imm;
  decoded.size = 16;

  out << "ldr " << register_names[static_cast<std::size_t>(rt)] << ", [" << register_names[static_cast<std::size_t>(rn)] 
      << ", #0x" << std::hex << static_cast<unsigned int>(decoded.imm) << "]";

  decoded.instr = out.str();
}

void Cpu::execute_thumb16_ldr_word_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + static_cast<std::uint32_t>(decoded.imm);
  const std::uint32_t value = memory.read_32bit(addr);
  write_reg(decoded.rd, value);
}
/* adds Rd, Rn, Rm */ 
void Cpu::decode_thumb16_adds_subs_reg_group(DecodedInstruction& decoded){
  const std::uint8_t reg_imm = (ir_ >> 6U) & 0x7U;

  decoded.opcode = (ir_ >> 9) & 0x3U;
  decoded.rd = static_cast<Register>(ir_ & 0x7U);
  decoded.rn = static_cast<Register>((ir_ >> 3U) & 0x7U);
  decoded.size = 16;

  std::ostringstream out;
  switch(decoded.opcode){
    case 0b00:{

      decoded.rm = static_cast<Register>(reg_imm);
      decoded.execute = &Cpu::execute_thumb16_adds_regs;
      out << "adds " << register_names[static_cast<std::size_t>(decoded.rd)] << ", " << register_names[static_cast<std::size_t>(decoded.rn)]
            << ", " << register_names[static_cast<std::size_t>(decoded.rm)];
      decoded.instr = out.str();
      break;
      }

    case 0b01:{
      decoded.rm = static_cast<Register>(reg_imm);
      decoded.execute = &Cpu::execute_thumb16_subs_regs;
      
      out << "subs " << register_names[static_cast<std::size_t>(decoded.rd)] << ", " << register_names[static_cast<std::size_t>(decoded.rn)]
          << ", " << register_names[static_cast<std::size_t>(decoded.rm)];
      decoded.instr = out.str();

      break;

    }

    case 0b10:{

      decoded.imm = static_cast<uint32_t>(reg_imm);
      decoded.execute = &Cpu::execute_thumb16_adds_imm_regs;

      out << "adds " << register_names[static_cast<std::size_t>(decoded.rd)] << ", " << register_names[static_cast<std::size_t>(decoded.rn)]
          << ", 0x" << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;


    }
    case 0b11:{

        decoded.imm = static_cast<uint32_t>(reg_imm);
        decoded.execute = &Cpu::execute_thumb16_subs_imm_regs;

        out << "subs " << register_names[static_cast<std::size_t>(decoded.rd)] << ", " << register_names[static_cast<std::size_t>(decoded.rn)]
            << ", 0x" << static_cast<unsigned int>(decoded.imm);
        decoded.instr = out.str();
        break;
      }
  };
}

void Cpu::execute_thumb16_adds_regs(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);

  const std::uint64_t wide_sum = static_cast<std::uint64_t>(rn) + static_cast<std::uint64_t>(rm);
  const std::uint32_t result = static_cast<std::uint32_t>(wide_sum);

  set_carry_flag((wide_sum >> 32U) != 0U);
  set_zero_flag(result == 0U);
  set_negative_flag(SIGN(result) != 0U);

  const bool overflow = (SIGN(rn) == SIGN(rm)) && (SIGN(result) != SIGN(rn));
  set_overflow_flag(overflow);

  write_reg(decoded.rd, result);
}

void Cpu::execute_thumb16_subs_regs(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);

  const std::uint64_t wide_diff = static_cast<std::uint64_t>(rn) - static_cast<std::uint64_t>(rm);
  const std::uint32_t result = static_cast<std::uint32_t>(wide_diff);

  set_carry_flag(rn >= rm);
  set_zero_flag(result == 0U);
  set_negative_flag(SIGN(result) != 0U);

  const bool overflow = (SIGN(rn) != SIGN(rm)) && (SIGN(result) != SIGN(rn));
  set_overflow_flag(overflow);

  write_reg(decoded.rd, result);
}

void Cpu::execute_thumb16_adds_imm_regs(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t imm = decoded.imm;

  const std::uint64_t wide_sum = static_cast<std::uint64_t>(rn) + static_cast<std::uint64_t>(imm);
  const std::uint32_t result = static_cast<std::uint32_t>(wide_sum);

  set_carry_flag((wide_sum >> 32U) != 0U);
  set_zero_flag(result == 0U);
  set_negative_flag(SIGN(result) != 0U);

  const bool overflow = (SIGN(rn) == SIGN(imm)) && (SIGN(result) != SIGN(rn));
  set_overflow_flag(overflow);

  write_reg(decoded.rd, result);
}

void Cpu::execute_thumb16_subs_imm_regs(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t imm = decoded.imm;
  
  const std::uint64_t wide_diff = static_cast<std::uint64_t>(rn) -  static_cast<std::uint64_t>(imm);
  const std::uint32_t result = static_cast<std::uint32_t>(wide_diff);


  set_carry_flag(rn >= imm);
  set_zero_flag(result == 0U);
  set_negative_flag(SIGN(result) != 0U);

  const bool overflow = (SIGN(rn) != SIGN(imm)) && (SIGN(result) != SIGN(rn));
  set_overflow_flag(overflow);


  write_reg(decoded.rd, result);
}

void Cpu::decode_thumb16_adds_imm(DecodedInstruction& decoded){

  decoded.opcode = (ir_ >> 11) & 0x1f;
  decoded.imm = ir_ & 0xff;
  decoded.rd = static_cast<Register>((ir_ >> 8)& 0x7);
  decoded.execute = &Cpu::execute_thumb16_adds_imm;
  decoded.size = 16;

  std::ostringstream out;
  out << "adds " << register_names[static_cast<std::size_t>(decoded.rd)] << ", #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
  decoded.instr = out.str();
}

void Cpu::execute_thumb16_adds_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rd = read_reg(decoded.rd);
  const std::uint32_t imm = static_cast<std::uint32_t>(decoded.imm);
  const std::uint64_t wide_sum = static_cast<std::uint64_t>(rd) + static_cast<std::uint64_t>(decoded.imm);
  const std::uint32_t result = static_cast<uint32_t>(wide_sum);

  set_carry_flag((wide_sum >> 32U) != 0U);
  set_zero_flag(result == 0U);
  set_negative_flag(SIGN(result) != 0U);
  
  const bool overflow = (SIGN(rd) == SIGN(imm)) && 
                        (SIGN(result) != SIGN(rd));
  set_overflow_flag(overflow);

  write_reg(decoded.rd, result);
}

void Cpu::decode_thumb16_subs_imm(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 11) & 0x1f;
  decoded.imm = ir_ & 0xff;
  decoded.rd = static_cast<Register>((ir_ >> 8) & 0x7);
  decoded.execute = &Cpu::execute_thumb16_subs_imm;
  decoded.size = 16;

  std::ostringstream out;
  out << "subs " << register_names[static_cast<std::size_t>(decoded.rd)] << ", #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
  decoded.instr = out.str();
}

void Cpu::execute_thumb16_subs_imm(const DecodedInstruction& decoded, Memory& memory){
  write_reg(decoded.rd, read_reg(decoded.rd) + decoded.imm);
}



// B label: 11100 | imm11, where branch offset = sign_extend(imm11 << 1)
void Cpu::decode_thumb16_uncond_branch(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 11) & 0x1FU;
  std::uint32_t offset = (ir_ & 0x7FFU) << 1U;
  if(offset & 0x800U)
    offset |= 0xFFFFF000U;
  decoded.imm = static_cast<std::int32_t>(offset);
  decoded.execute = &Cpu::execute_thumb16_uncond_branch;
  decoded.size = 16;

  std::ostringstream out;
  out << "B #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
  decoded.instr = out.str();

}

void Cpu::execute_thumb16_uncond_branch(const DecodedInstruction& decoded, Memory& memory){
  /* Based on CPU pipeline of the ARM architecture, the hardware_pc and emulator_pc (apart of the regs_)
   * are different values so i just used a simple hardware_pc to simulate that
   */
  std::uint32_t hardware_pc = read_reg(Register::PC) + 2;
  write_reg(Register::PC, hardware_pc + static_cast<std::uint32_t>(decoded.imm));
}

void Cpu::decode_thumb16_ldmia(DecodedInstruction& decoded){
  const std::uint32_t opcode = (ir_ >> 11) & 0x1FU;
  const Register rn = static_cast<Register>((ir_ >> 8) & 0x7U);
  const std::uint16_t reg_list = ir_ & 0xFFU;


  std::ostringstream out;
  out << "ldmia " << register_names[static_cast<std::size_t>(rn)] << ", {";
  bool first = true;
  bool reg_writeback = true; 
  for(int i = 0; i < 8; i++){
    std::uint16_t reg = (reg_list >> i) & 0x1U;
    if(reg && first){
      first = false;
      out << register_names[i];
    }else if(reg){
      out << ", " << register_names[i];
    }

    if(reg && (i == static_cast<int>(rn)))
      reg_writeback = false;
  }

  out << "}";
  decoded.opcode = opcode;
  decoded.rn = rn;
  decoded.reg_list = reg_list;
  decoded.execute = &Cpu::execute_thumb16_ldmia;
  decoded.instr = out.str();
  decoded.size = 16;
  if(reg_writeback)
    decoded.instr.insert(8, 1,'!');

}

void Cpu::execute_thumb16_ldmia(const DecodedInstruction& decoded, Memory& memory){
  std::uint32_t starting_addr = read_reg(decoded.rn);
  bool in_list = false;
  for(int i = 0; i < 8; i++){
    std::uint8_t reg = (decoded.reg_list >> i) & 0x1U;
    if(reg){
      std::uint32_t value = memory.read_32bit(starting_addr);
      write_reg(static_cast<Register>(i), value);
      starting_addr += 4;
      if(static_cast<int>(decoded.rn) == i)
        in_list = true;
    }
  }
  if(!in_list)
    write_reg(decoded.rn, starting_addr);
}

void Cpu::decode_thumb16_push_misc_group(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 9U) & 0x1U;
  decoded.reg_list = ir_ & 0xFFU;
  if(ir_ & (1U << 8U))
    decoded.reg_list |= (1U << 14U);

  decoded.size = 16;

  std::ostringstream out;

  switch (decoded.opcode) {
    case 0: {
      decoded.execute = &Cpu::execute_thumb16_push;
      out << "push {";
      bool first = true;
      for (std::size_t i = 0; i < 8; ++i) {
        if (decoded.reg_list & (1U << i)) {
          if (!first)
            out << ", ";
            out << register_names[i];
            first = false;
          }
        }

        if (decoded.reg_list & (1U << 14U)) {
          if (!first)
            out << ", ";
          out << "lr";
          }
          out << "}";
          decoded.instr = out.str();
          break;
        }

    case 1:
      std::cout << "Undefined!" << std::endl;
      break;
    }
}

//complete push
void Cpu::execute_thumb16_push(const DecodedInstruction& decoded, Memory& memory){
  std::uint32_t count = 0;

    for (int i = 0; i < 8; ++i) {
      if (decoded.reg_list & (1U << i))
        ++count;
  }

  if (decoded.reg_list & (1U << 14U))
    ++count;
  const std::uint32_t old_sp = read_reg(Register::SP);
  const std::uint32_t new_sp = old_sp - (count * 4U);
  std::uint32_t address = new_sp;

  for (int i = 0; i < 8; ++i) {
      if (decoded.reg_list & (1U << i)) {
        memory.write_32bit(address, regs_[i]);
        address += 4U;
      }
  }

  if (decoded.reg_list & (1U << 14U)) 
      memory.write_32bit(address, read_reg(Register::LR));

  write_reg(Register::SP, new_sp);
}

void Cpu::decode_thumb16_cmp_imm(DecodedInstruction& decoded){
  const std::uint8_t opcode = static_cast<std::uint8_t>((ir_ >> 11) & 0x1FU);
  const Register rn = static_cast<Register>((ir_ >> 8) & 0x7U);
  const std::uint8_t imm = static_cast<std::uint8_t>(ir_ & 0xFFU);

  std::ostringstream out;
  
  out << "cmp " << register_names[static_cast<std::size_t>(rn)] << ", #0x" << std::hex << static_cast<unsigned int>(imm);

  decoded.opcode = opcode;
  decoded.rn = rn;
  decoded.imm = imm;
  decoded.execute = &Cpu::execute_thumb16_cmp_imm;
  decoded.instr = out.str();
  decoded.size = 16;
}

void Cpu::execute_thumb16_cmp_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t imm = static_cast<std::uint32_t>(decoded.imm);
  const std::uint32_t result = rn - imm; 

  set_negative_flag((result >> 31U) != 0U);
  set_zero_flag(result == 0U);
  set_carry_flag(rn >= imm);

  const bool overflow = (SIGN(rn) != SIGN(imm)) && (SIGN(result) != SIGN(rn));
  set_overflow_flag(overflow);

}

void Cpu::decode_thumb16_pop_misc_group(DecodedInstruction& decoded){
  const std::uint8_t op = (ir_ >> 9) & 0x1U;
  const std::uint16_t pc_pop = ((ir_ & (1U << 8U)) << 7U);
  const std::uint16_t reg_list = pc_pop | (ir_ & 0xFFU);

  std::ostringstream out;

  switch (op) {
    case 0:{
      decoded.reg_list = reg_list;
      decoded.size = 16;

      out << "pop {";
      bool first = true;
      for(std::size_t i = 0; i < 16; i++){
        if(decoded.reg_list & (1U << i)){
          if(!first)
            out << ", ";
          out << register_names[i];
          first = false;
        }
      }
      out << "}";
      decoded.execute = &Cpu::execute_thumb16_pop;
      decoded.instr = out.str();
      break;    
    }
    case 1:{
      break;
    }
    default:
      break;
  }

}

void Cpu::execute_thumb16_pop(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t curr_sp = read_reg(Register::SP);
  std::uint32_t new_sp = curr_sp;

  for (int i = 0; i < 8; ++i) {
    if (decoded.reg_list & (1U << i)) {
      std::uint32_t value = memory.read_32bit(new_sp);
      write_reg(static_cast<Register>(i), value);
      new_sp += 4U;
    }
  }
  if (decoded.reg_list & (1U << 15U)){
    std::uint32_t value = memory.read_32bit(new_sp);
    if((value & 1U) == 0U)
      throw std::runtime_error("Invalid Thumb branch target");

    write_reg(Register::PC, value & ~1U);
    new_sp += 4;
  }

  write_reg(Register::SP, new_sp);
}

void Cpu::decode_thumb16_data_processing_reg(DecodedInstruction& decoded){
  const std::uint8_t op = static_cast<std::uint8_t>((ir_ >> 6U) & 0xFU);
  const Register rn = static_cast<Register>(ir_ & 0x7U);
  const Register rm = static_cast<Register>((ir_ >> 3U) & 0x7U);


  decoded.opcode = op;
  decoded.rn = rn;
  decoded.rm = rm;
  decoded.size = 16;
  std::ostringstream out;

  switch(op){
    case 0b0000:{
      decoded.execute = &Cpu::execute_thumb16_ands_reg;
      out << "ands " << register_names[static_cast<std::size_t>(rn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }

    case 0b0001:{
      decoded.execute = &Cpu::execute_thumb16_bitwise_xor_reg;
      out << "eors " << register_names[static_cast<std::size_t>(rn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    } 
    case 0b1010:{ // CMP
      decoded.execute = &Cpu::execute_thumb16_cmp_reg;
      out << "cmp " << register_names[static_cast<std::size_t>(rn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }
    case 0b1100:{ //bitwise or
      decoded.execute = &Cpu::execute_thumb16_bitwise_or;
      out << "orrs " << register_names[static_cast<std::size_t>(rn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }

    case 0b1110:{
      decoded.execute = &Cpu::execute_thumb16_bit_clear_reg;
      out << "bics " << register_names[static_cast<std::size_t>(rn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
    }
    default:
      break;
  }
}

void Cpu::execute_thumb16_ands_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rn & rm;

  write_reg(decoded.rn, result);
  
  set_negative_flag((result >> 31) & 0x1U);
  set_zero_flag(result == 0);
}

void Cpu::execute_thumb16_bitwise_xor_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rn ^ rm;
  
  write_reg(decoded.rn, result);
  
  set_negative_flag((result >> 31) & 0x1U);
  set_zero_flag(result == 0);


void Cpu::execute_thumb16_bitwise_or(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rm | rn;

  write_reg(decoded.rn, result);

  set_negative_flag((result >> 31U) & 0x1U);
  set_zero_flag(result == 0);
}

void Cpu::execute_thumb16_bit_clear_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rn & (~rm);

  write_reg(decoded.rn, result);

  set_negative_flag((result >> 31U) & 0x1U);
  set_zero_flag(result == 0);
}




void Cpu::decode_thumb16_special_data_processing_group(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 10U) & 0x3FU;
  decoded.size = 16;

  const std::uint8_t op = static_cast<std::uint8_t>((ir_ >> 8U) & 0x3U);
  const Register rdn = static_cast<Register>(((ir_ >> 4U) & 0x8U) | (ir_ & 0x7U));
  const Register rm = static_cast<Register>((ir_ >> 3U) & 0xFU);

  std::ostringstream out;

  switch(op){
    case 0b00:{ // ADD
      decoded.rd = rdn;
      decoded.rm = rm;
      decoded.execute = &Cpu::execute_thumb16_special_add_reg;

      out << "add " << register_names[static_cast<std::size_t>(rdn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }

    case 0b01:{ // CMP
      decoded.rn = rdn;
      decoded.rm = rm;
      decoded.execute = &Cpu::execute_thumb16_cmp_reg;

      out << "cmp " << register_names[static_cast<std::size_t>(rdn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }

    case 0b10:{ // MOV
      decoded.rd = rdn;
      decoded.rm = rm;
      decoded.execute = &Cpu::execute_thumb16_special_mov_reg;

      out << "mov " << register_names[static_cast<std::size_t>(rdn)] << ", " << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }

    case 0b11:{ // BX / BLX
      std::uint8_t bmode = (ir_ >> 7) & 0x1U;
      decoded.rm = rm;
      if(bmode){
        decoded.execute = &Cpu::execute_thumb16_special_blx_reg;
        out << "blx";
      }else {
        decoded.execute = &Cpu::execute_thumb16_special_bx_reg;
        out << "bx ";
      }

      out << register_names[static_cast<std::size_t>(rm)];
      decoded.instr = out.str();
      break;
    }
  }
}

void Cpu::execute_thumb16_special_add_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t result = read_reg(decoded.rd) + read_reg(decoded.rm);
  write_reg(decoded.rd, result);
}

void Cpu::execute_thumb16_special_mov_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t value = read_reg(decoded.rm);
  write_reg(decoded.rd, value);
}

void Cpu::execute_thumb16_cmp_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rn - rm;

  set_negative_flag((result >> 31U) != 0U);
  set_zero_flag(result == 0U);
  set_carry_flag(rn >= rm);

  const bool overflow = (SIGN(rn) != SIGN(rm)) && (SIGN(result) != SIGN(rn));
  set_overflow_flag(overflow);
}


void Cpu::execute_thumb16_special_blx_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t new_lr = read_reg(Register::PC) | 1U;
  const std::uint32_t target = read_reg(decoded.rm);
  if((target & 1U) == 0U)
    throw std::runtime_error("Invalid Thumb branch target");

  write_reg(Register::LR, new_lr);
  const std::uint32_t new_pc = target & ~1U;
  write_reg(Register::PC, new_pc);
}

void Cpu::execute_thumb16_special_bx_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t target = read_reg(decoded.rm);
  if((target & 1U) == 0U)
    throw std::runtime_error("Invalid Thumb branch target");

  const std::uint32_t new_pc = read_reg(decoded.rm) & ~1U;
  write_reg(Register::PC, new_pc);
}


void Cpu::decode_thumb16_sp_add_sub_group(DecodedInstruction& decoded){
  const std::uint8_t opcode = static_cast<std::uint8_t>((ir_ >> 8));
  const std::uint8_t op = (ir_ >> 7) & 0x1U;
  const std::uint32_t imm = (ir_ & 0x7FU) << 2;
  decoded.imm = imm;
  decoded.rd = Register::SP;
  decoded.size = 16;

  std::ostringstream out;
  switch (opcode) {
    case 0b10110000:{
      decoded.execute = (op) ? &Cpu::execute_thumb16_sp_sub_imm : &Cpu::execute_thumb16_sp_add_imm;
      const std::string op_str = (op) ? "sub " : "add ";
      out << op_str << " sp, #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
      }
    default:
      
      break;
  }
}

void Cpu::execute_thumb16_sp_add_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t new_sp = read_reg(Register::SP) + static_cast<std::uint32_t>(decoded.imm);
  write_reg(Register::SP, new_sp);
}

void Cpu::execute_thumb16_sp_sub_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t new_sp = read_reg(Register::SP) - static_cast<std::uint32_t>(decoded.imm);
  write_reg(Register::SP, new_sp);
}

void Cpu::decode_thumb16_add_rd_sp_imm(DecodedInstruction& decoded){
  const std::uint8_t opcode = static_cast<std::uint8_t>((ir_ >> 11));
  const Register rd = static_cast<Register>((ir_ >> 8) & 0x7U);
  const std::uint32_t imm = (ir_ & 0xFFU) << 2;
  std::ostringstream out;

  decoded.opcode = opcode;
  decoded.imm = imm;
  decoded.rd = rd;
  decoded.execute = &Cpu::execute_thumb16_add_rd_sp_imm;
  decoded.size = 16;
  out << "add " << register_names[static_cast<std::size_t>(rd)] << ", sp, #0x" << std::hex << static_cast<unsigned int>(imm);
  decoded.instr = out.str();
}

void Cpu::execute_thumb16_add_rd_sp_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t result = read_reg(Register::SP) + static_cast<std::uint32_t>(decoded.imm);
  write_reg(decoded.rd, result);
} 

void Cpu::decode_thumb16_cond_branch_group(DecodedInstruction& decoded){
  decoded.opcode = (ir_ >> 12U) & 0xFU;
  std::uint32_t offset = (ir_ & 0xFFU) << 1U;
  if(offset & 0x100U)
    offset |= 0xFFFFFE00U;
  decoded.imm = static_cast<std::int32_t>(offset);
  const std::uint8_t cond = static_cast<std::uint8_t>((ir_ >> 8U) & 0xFU);
  decoded.size = 16;
  std::ostringstream out;

  switch(cond){
    case 0x0:
      decoded.execute = &Cpu::execute_thumb16_cond_branch_beq;
      out << "beq #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
    case 0x1:
      decoded.execute = &Cpu::execute_thumb16_cond_branch_bne;
      out << "bne #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
    case 0x2:
      decoded.execute = &Cpu::execute_thumb16_cond_branch_bcs;
      out << "bcs #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;

    case 0x3:
      decoded.execute = &Cpu::execute_thumb16_cond_branch_bcc;
      out << "bcc #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;

    case 0xD:
      decoded.execute = &Cpu::execute_thumb16_cond_branch_ble;
      out << "ble #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
    
    case 0xA:
      decoded.execute = &Cpu::execute_thumb16_cond_branch_bge;
      out << "bge #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
  }

}

void Cpu::execute_thumb16_cond_branch_beq(const DecodedInstruction& decoded, Memory& memory){
  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_zero_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

void Cpu::execute_thumb16_cond_branch_bne(const DecodedInstruction& decoded, Memory& memory){
  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(!read_zero_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

void Cpu::execute_thumb16_cond_branch_bcs(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_carry_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

void Cpu::execute_thumb16_cond_branch_bcc(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(!read_carry_flag())
    write_reg(Register::PC,static_cast<std::uint32_t>(target));
}

void Cpu::execute_thumb16_cond_branch_ble(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_zero_flag() || read_negative_flag() != read_overflow_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

void Cpu::execute_thumb16_cond_branch_bge(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_negative_flag() == read_overflow_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

void Cpu::decode_thumb16_logical_shift_left(DecodedInstruction& decoded){

  const std::uint16_t opcode = (ir_ >> 11) & 0x1FU;
  const std::uint16_t imm5 = (ir_ >> 6) & 0x1FU;
  const std::uint16_t rm = (ir_ >> 3) & 0x7U;
  const std::uint16_t rd = ir_ & 0x7U;

  decoded.opcode = opcode;
  decoded.imm = static_cast<std::int32_t>(imm5);
  decoded.rm = static_cast<Register>(rm);
  decoded.rd = static_cast<Register>(rd);

  std::ostringstream out;
  out << "lsls " << register_names[static_cast<std::size_t>(rd)] << ", " << register_names[static_cast<std::size_t>(rm)] 
      << " #0x" << std::hex << static_cast<unsigned int>(imm5);
  decoded.instr = out.str();
  decoded.size = 16;
  decoded.execute = &Cpu::execute_thumb16_logical_shift_left;
}

void Cpu::execute_thumb16_logical_shift_left(const DecodedInstruction& decoded, Memory& memory){
  const std::uint64_t rm = static_cast<std::uint64_t>(read_reg(decoded.rm));
  const std::uint64_t result = rm << static_cast<std::uint64_t>(decoded.imm);
  write_reg(decoded.rd, static_cast<std::uint32_t>(result));

  set_negative_flag((static_cast<std::uint32_t>(result) >> 31U) != 0U);
  set_zero_flag(static_cast<std::uint32_t>(result) == 0U);
  if(decoded.imm != 0)
    set_carry_flag((result >> 32U) & 0x1U);

}

void Cpu::decode_thumb16_logical_shift_right(DecodedInstruction& decoded){
  const std::uint16_t opcode = (ir_ >> 11) & 0x1FU;
  const std::uint16_t imm5 = (ir_ >> 6) & 0x1FU;
  const std::uint16_t rm = (ir_ >> 3) & 0x7U;
  const std::uint16_t rd = ir_ & 0x7U;

  decoded.opcode = opcode;
  decoded.imm = static_cast<std::int32_t>(imm5);
  decoded.rm = static_cast<Register>(rm);
  decoded.rd = static_cast<Register>(rd);

  std::ostringstream out;
  out << "lsrs " << register_names[static_cast<std::size_t>(rd)] << ", " << register_names[static_cast<std::size_t>(rm)] 
      << " #0x" << std::hex << static_cast<unsigned int>(imm5);
  decoded.instr = out.str();
  decoded.size = 16;
  decoded.execute = &Cpu::execute_thumb16_logical_shift_right;
}

void Cpu::execute_thumb16_logical_shift_right(const DecodedInstruction& decoded, Memory& memory){
  const std::uint64_t rm = static_cast<std::uint64_t>(read_reg(decoded.rm));
  const std::uint64_t result = rm >> static_cast<std::uint64_t>(decoded.imm);
  write_reg(decoded.rd, static_cast<std::uint32_t>(result));

  set_negative_flag((static_cast<std::uint32_t>(result) >> 31U) != 0U);
  set_zero_flag(static_cast<std::uint32_t>(result) == 0U);
  if(decoded.imm != 32)
    set_carry_flag((result >> 32U) & 0x1U);

}

void Cpu::decode_thumb16_str_ldr_group(DecodedInstruction& decoded){
  const std::uint16_t opcode = (ir_ >> 11) & 0x1FU;
  const bool load = (ir_ >> 11) & 0x1U; 
  const std::uint32_t imm = (ir_ >> 6) & 0x1FU;
  const Register rn = static_cast<Register>((ir_ >> 3) & 0x7U);
  const Register rm = static_cast<Register>(ir_ & 0x7U);

  decoded.opcode = opcode;
  decoded.imm = imm;
  decoded.rn = rn;
  decoded.rm = rm;

  std::ostringstream out;
  if(load){
    decoded.execute = &Cpu::execute_thumb16_ldr_reg_byte;
    out << "ldrb ";
  }else{
    decoded.execute = &Cpu::execute_thumb16_str_reg_byte;
    out << "strb ";
  }
  out << register_names[static_cast<std::size_t>(rm)] << ", [" << register_names[static_cast<std::size_t>(rn)] 
      << ", #0x" << std::hex << static_cast<unsigned int>(imm) << "]";
  decoded.instr = out.str();
  decoded.size = 16;
}

void Cpu::execute_thumb16_str_reg_byte(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + static_cast<std::uint32_t>(decoded.imm);
  const std::uint8_t value = static_cast<std::uint8_t>(read_reg(decoded.rm));
  memory.write_8bit(addr, value);
}

void Cpu::execute_thumb16_ldr_reg_byte(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + static_cast<std::uint32_t>(decoded.imm);
  const std::uint8_t value = memory.read_8bit(addr);
  write_reg(decoded.rm, static_cast<std::uint32_t>(value));
}

void Cpu::decode_thumb32_branch_group(DecodedInstruction& decoded){
  const std::uint16_t first_halfword = static_cast<std::uint16_t>(ir_ >> 16U);
  const std::uint16_t second_halfword = static_cast<std::uint16_t>(ir_);

  const std::uint16_t op = second_halfword & 0xD000U; // 1101 0000 0000 0000
  const std::uint32_t s = (first_halfword >> 10U) & 0x1U;
  const std::uint8_t j1 = (second_halfword >> 13U) & 0x1U;
  const std::uint8_t j2 = (second_halfword >> 11U) & 0x1U;

  std::ostringstream out;

  switch (op) {
    case 0xD000U: {
      decoded.execute = &Cpu::execute_thumb32_branch_bl;
  
      const std::uint32_t i1 = (~(j1 ^ s)) & 0x1U;
      const std::uint32_t i2 = (~(j2 ^ s)) & 0x1U;

      const std::uint32_t imm10 = first_halfword & 0x3FFU;
      const std::uint32_t imm11 = second_halfword & 0x7FFU;

      std::uint32_t offset = (s << 24U) |
                             (i1 << 23U) |
                             (i2 << 22U) |
                             (imm10 << 12U) |
                             (imm11 << 1U);

      if(s)
        offset |= 0xFE000000U;

      decoded.imm = static_cast<std::int32_t>(offset);

      out << "bl #0x" << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
    }
    default:
      break;
  }
  decoded.size = 32;
}

void Cpu::execute_thumb32_branch_bl(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t arch_pc = regs_[static_cast<std::size_t>(Register::PC)];

  const std::int64_t target = static_cast<std::int64_t>(arch_pc) + static_cast<std::int64_t>(decoded.imm);
  write_reg(Register::LR, arch_pc | 1U);
  write_reg(Register::PC,static_cast<uint32_t>(target));
}

void Cpu::decode_thumb32_load_store_multiple(DecodedInstruction& decoded){
  const std::uint8_t op = (ir_ >> 23) & 3U;
  const std::uint8_t op_stlb = (ir_ >> 20) & 1U; 
  const std::uint8_t op_wb = (ir_ >> 21) & 1U;
  const Register base_reg = static_cast<Register>((ir_ >> 16) & 0xFU);

  decoded.write_back = op_wb;
  decoded.reg_list = static_cast<std::uint16_t>(ir_ & 0xFFFFU);
  decoded.rn = base_reg;
  std::ostringstream out;

  if(op == 0b01){
    // stmia.w or ldmia.w
    if(!op_stlb){
      decoded.execute = &Cpu::execute_thumb32_stmia;
      out << "stmia.w ";
    }else {
      
    }
  }else if(op == 0b10){
    //stmdb or ldmb
    if(!op_stlb){

    }else {

    }
  }

  out << register_names[static_cast<std::size_t>(base_reg)];
  if(op_wb)
    out << "!";
  out << ", {";

  bool first = true;
  for (std::size_t i = 0; i < 16; ++i) {
    if (decoded.reg_list & (1U << i)) {
      if (!first)
        out << ", ";
      out << register_names[i];
      first = false;
    }
  }
  out << "}";
  decoded.instr = out.str();
  decoded.size = 32;
}

void Cpu::execute_thumb32_stmia(const DecodedInstruction& decoded, Memory& memory){
  std::uint32_t curr_addr = read_reg(decoded.rn);
  for(std::size_t i = 0; i < 16; i++){
    if((decoded.reg_list >> i) & 0x1U){
      memory.write_32bit(curr_addr, read_reg(static_cast<Register>(i)));
      curr_addr += 4;
    }
  }

  if(decoded.write_back)
    write_reg(decoded.rn, curr_addr);

}

/* No Operation - NOP instruction */

void Cpu::decode_nop(DecodedInstruction& decoded){
  decoded.instr = "nop";
  decoded.size = 32;
}

void Cpu::cpu_state() const {

    auto print_reg = [this](const char* name, Register reg) {
        std::cout
            << std::right
            << std::setw(3)
            << std::setfill(' ')
            << name
            << " 0x"
            << std::hex
            << std::setw(8)
            << std::setfill('0')
            << read_reg(reg)
            << std::setfill(' ');
    };

    std::cout
        << "┌───────────────────────────────────┐\n"
        << "│             CPU STATE             │\n"
        << "├───────────────────────────────────┤\n";

    std::cout << "│ ";
    print_reg("PC", Register::PC);
    std::cout << "    ";
    print_reg("SP", Register::SP);
    std::cout << "  │\n";

    std::cout << "│ ";
    print_reg("LR", Register::LR);
    std::cout << "\t\t    │\n";

    std::cout
        << "├───────────────────────────────────┤\n";

    std::cout << "│ ";
    print_reg("R0", Register::R0);
    std::cout << "     ";
    print_reg("R1", Register::R1);
    std::cout << " │\n";

    std::cout << "│ ";
    print_reg("R2", Register::R2);
    std::cout << "     ";
    print_reg("R3", Register::R3);
    std::cout << " │\n";

    std::cout << "│ ";
    print_reg("R4", Register::R4);
    std::cout << "     ";
    print_reg("R5", Register::R5);
    std::cout << " │\n";

    std::cout << "│ ";
    print_reg("R6", Register::R6);
    std::cout << "     ";
    print_reg("R7", Register::R7);
    std::cout << " │\n";

    std::cout << "│ ";
    print_reg("R8", Register::R8);
    std::cout << "     ";
    print_reg("R9", Register::R9);
    std::cout << " │\n";

    std::cout << "│ ";
    print_reg("R10", Register::R10);
    std::cout << "     ";
    print_reg("R11", Register::R11);
    std::cout << " │\n";

    std::cout << "│ ";
    print_reg("R12", Register::R12);
    std::cout << "\t\t    │\n";

    std::cout
        << "├───────────────────────────────────┤\n";

    // Add flags here, for example:
    std::cout << "│ N = " << read_negative_flag()
              << "  Z = " << read_zero_flag()
              << "  C = " << read_carry_flag()
              << "  V = " << read_overflow_flag()
              << "  Q = " << read_saturation_flag()
              << " │\n";

    std::cout
        << "└───────────────────────────────────┘\n"
        << std::dec
        << std::setfill(' ');
}

/*
 * I have an instruction : 0x2003 movs r0, #3
 *
 * 0010 0000 0000 0011; to get the opcode, shift >> 10 & 0x1f; this becomes 0000 0000 0000 1000
 * using that number, I use that as an index so instr_arr[0b00100] = &movs_instr_handler.
 *
 * Here it
 */
