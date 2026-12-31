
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
#include "memory_map.hpp"

namespace{
  
  // Added by Codex
  constexpr std::string_view conditions[] = {
    "eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc",
    "hi", "ls", "ge", "lt", "gt", "le", "al", "nv"
  };

  /// @author Codex
  std::string_view reg_name(Cpu::Register reg){
    return Cpu::register_names[static_cast<std::size_t>(reg)];
  }

  /// @author Codex
  std::uint32_t rotate_right(std::uint32_t value, unsigned amount){
    amount &= 31U;
    return amount ? (value >> amount) | (value << (32U - amount)) : value;
  }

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

  // Added by Codex
  for(unsigned i = 0b101100; i <= 0b101111; i++)
    this->handler_table_[i] = &Cpu::decode_thumb16_misc_group;

  for(unsigned i = 0b010100; i <= 0b010111; i++)
    this->handler_table_[i] = &Cpu::decode_thumb16_load_store;
  for(unsigned i = 0b100000; i <= 0b100011; i++)
    this->handler_table_[i] = &Cpu::decode_thumb16_load_store;

  this->handler_table_[0b110000] = &Cpu::decode_thumb16_stmia;
  this->handler_table_[0b110001] = &Cpu::decode_thumb16_stmia;

  this->handler_table_[0b001010] = &Cpu::decode_thumb16_cmp_imm;
  this->handler_table_[0b001011] = &Cpu::decode_thumb16_cmp_imm;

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

  this->handler_table_[0b000100] = &Cpu::decode_thumb16_arith_shift_right;
  this->handler_table_[0b000101] = &Cpu::decode_thumb16_arith_shift_right;

  this->handler_table_[0b111100] = &Cpu::decode_thumb32_branch_group;
  this->handler_table_[0b111101] = &Cpu::decode_thumb32_branch_group;

  this->handler_table_[0b111010] = &Cpu::decode_thumb32_load_store_multiple;
  // Added by Codex
  this->handler_table_[0b111110] = &Cpu::decode_thumb32_load_store;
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
  // Added by Codex
  regs_.fill(0);
  flags_ = it_state_ = ipsr_ = control_ = basepri_ = 0;
  inactive_sp_ = 0;
  primask_ = faultmask_ = exclusive_valid_ = event_ = false;
  wait_state_ = WaitState::Running;
  regs_[static_cast<std::size_t>(Register::SP)] = memory.read_32bit(0); // stores first val in vector table to SP
  std::uint32_t reset_hand = memory.read_32bit(4); // retrieves reset_hand & 1

  if(!(reset_hand & 0x1)){
    throw std::runtime_error("thumb state is not on!");
  }
  regs_[static_cast<std::size_t>(Register::PC)] = reset_hand & (~1);
  cpu_state();
}


void Cpu::cycle(Memory& memory){
  
  // Added by Codex
  if(wait_state_ != WaitState::Running)
    return;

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

  // Added by Codex
  // Advance ITSTATE even if this instruction fails its condition.
  const bool in_it = it_state_ != 0;
  if(in_it){
    const bool passed = condition_passed(it_state_ >> 4U);
    it_state_ = (it_state_ & 7U) ? (it_state_ & 0xE0U) | ((it_state_ << 1U) & 0x1FU) : 0;
    if(!passed)
      return;
  }

  decode_instruction(decoded_instr, handler_id);

  if(decoded_instr.execute == nullptr){
    std::cout << "No Operation; No assigned execution handler!" << std::endl;
    return;
  }
  debug_access(decoded_instr.instr, decoded_instr.size);

  ExecuteHandler execute = decoded_instr.execute;
  // Added by Codex
  // Narrow instructions with implicit flag updates preserve APSR inside IT.
  const bool implicit_flags = ir_ < 0x4400U &&
      execute != &Cpu::execute_thumb16_cmp_imm && execute != &Cpu::execute_thumb16_cmp_reg &&
      execute != &Cpu::execute_tst && execute != &Cpu::execute_thumb16_cmn;
  const std::uint32_t saved_flags = flags_;
  // Added by Codex to include existing stores in the local exclusive monitor.
  if(exclusive_valid_)
    check_store(decoded_instr);
  (this->*execute)(decoded_instr, memory);
  // Added by Codex. BX and POP have already cleared the Thumb bit.
  if(ipsr_ && (execute == &Cpu::execute_thumb16_special_bx_reg ||
               (execute == &Cpu::execute_thumb16_pop && (decoded_instr.reg_list & 0x8000U))) &&
     read_reg(Register::PC) >= 0xFFFFFFF0U)
    branch_exchange(read_reg(Register::PC) | 1U, memory);

  if(in_it && implicit_flags)
    flags_ = saved_flags;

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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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
/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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
/// @author Alex Bendezu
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

/// @author Alex Bendezu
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

/// @author Alex Bendezu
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
      // Added by Codex to keep BICS out of the new fallback.
      break;
    }
    // Added by Codex for the remaining data processing instructions.
    default:
      decode_thumb16_alu(decoded);
      break;
  }
}

/// @author Codex
void Cpu::decode_thumb16_alu(DecodedInstruction& decoded){
  static constexpr std::string_view names[] = {
    "ands", "eors", "lsls", "lsrs", "asrs", "adcs", "sbcs", "rors",
    "tst", "rsbs", "cmp", "cmn", "orrs", "muls", "bics", "mvns"
  };
  decoded.rd = decoded.rn;
  decoded.set_flags = true;
  switch(decoded.opcode){
    case 2: case 3: case 4: case 7:
      decoded.shift_type = decoded.opcode == 7 ? 3 : decoded.opcode - 2;
      decoded.execute = &Cpu::execute_shift_reg;
      break;
    case 5: decoded.execute = &Cpu::execute_adc; break;
    case 6: decoded.execute = &Cpu::execute_sbc; break;
    case 8: decoded.execute = &Cpu::execute_tst; break;
    case 9:
      decoded.rn = decoded.rm;
      decoded.immediate = true;
      decoded.execute = &Cpu::execute_rsb;
      break;
    case 11: decoded.execute = &Cpu::execute_thumb16_cmn; break;
    case 13: decoded.execute = &Cpu::execute_mul; break;
    case 15: decoded.execute = &Cpu::execute_mvn; break;
  }

  std::ostringstream out;
  out << names[decoded.opcode] << " " << reg_name(decoded.rd) << ", " << reg_name(decoded.rm);
  if(decoded.opcode == 9)
    out << ", #0";
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::set_nz(std::uint32_t result){
  set_negative_flag(SIGN(result));
  set_zero_flag(result == 0U);
}

/// @author Codex
std::uint32_t Cpu::add_with_carry(std::uint32_t a, std::uint32_t b, bool carry, bool set_flags){
  const std::uint64_t sum = static_cast<std::uint64_t>(a) + b + carry;
  const std::uint32_t result = static_cast<std::uint32_t>(sum);
  if(set_flags){
    set_nz(result);
    set_carry_flag(sum >> 32U);
    set_overflow_flag(SIGN(a) == SIGN(b) && SIGN(result) != SIGN(a));
  }
  return result;
}

/// @author Codex
std::uint32_t Cpu::shift(std::uint32_t value, unsigned type, unsigned amount, bool& carry) const{
  if(!amount)
    return value;
  switch(type){
    case 0: // LSL
      carry = amount <= 32 && ((value >> (32U - amount)) & 1U);
      return amount < 32 ? value << amount : 0;
    case 1: // LSR
      carry = amount <= 32 && ((value >> (amount - 1U)) & 1U);
      return amount < 32 ? value >> amount : 0;
    case 2: // ASR
      carry = amount >= 32 ? SIGN(value) : (value >> (amount - 1U)) & 1U;
      return static_cast<std::int32_t>(value) >> (amount >= 32 ? 31 : amount);
    default: // ROR
      value = rotate_right(value, amount);
      carry = SIGN(value);
      return value;
  }
}

/// @author Codex
std::uint32_t Cpu::operand2(const DecodedInstruction& decoded, bool& carry) const{
  if(decoded.immediate){
    if(decoded.shift_amount)
      carry = SIGN(static_cast<std::uint32_t>(decoded.imm));
    return decoded.imm;
  }
  const std::uint32_t rm = read_reg(decoded.rm);
  if(decoded.shift_type == 3 && !decoded.shift_amount){ // RRX
    const std::uint32_t result = (std::uint32_t(carry) << 31U) | (rm >> 1U);
    carry = rm & 1U;
    return result;
  }
  return shift(rm, decoded.shift_type, decoded.shift_amount, carry);
}

/// @author Codex
void Cpu::execute_shift_reg(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  const unsigned amount = read_reg(decoded.rm) & 0xFFU;
  const std::uint32_t result = shift(read_reg(decoded.rn), decoded.shift_type, amount, carry);
  write_reg(decoded.rd, result);
  if(decoded.set_flags){
    set_nz(result);
    set_carry_flag(carry);
  }
}

/// @author Codex
void Cpu::execute_adc(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  const std::uint32_t rm = operand2(decoded, carry);
  write_reg(decoded.rd, add_with_carry(read_reg(decoded.rn), rm, read_carry_flag(), decoded.set_flags));
}

/// @author Codex
void Cpu::execute_sbc(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  const std::uint32_t rm = operand2(decoded, carry);
  write_reg(decoded.rd, add_with_carry(read_reg(decoded.rn), ~rm, read_carry_flag(), decoded.set_flags));
}

/// @author Codex
void Cpu::execute_rsb(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  const std::uint32_t rm = operand2(decoded, carry);
  write_reg(decoded.rd, add_with_carry(rm, ~read_reg(decoded.rn), true, decoded.set_flags));
}

/// @author Codex
void Cpu::execute_thumb16_cmn(const DecodedInstruction& decoded, Memory& memory){
  add_with_carry(read_reg(decoded.rn), read_reg(decoded.rm), false, true);
}

/// @author Codex
void Cpu::execute_mul(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t result = read_reg(decoded.rn) * read_reg(decoded.rm);
  write_reg(decoded.rd, result);
  if(decoded.set_flags)
    set_nz(result);
}

/// @author Codex
void Cpu::execute_thumb32_div(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  std::uint32_t result = 0;
  if(rm && decoded.opcode == 0xFB90U){
    // Widen before dividing so INT_MIN / -1 wraps to the low word.
    const std::int64_t dividend = static_cast<std::int32_t>(rn);
    result = static_cast<std::uint32_t>(dividend / static_cast<std::int32_t>(rm));
  }else if(rm){
    result = rn / rm;
  }
  write_reg(decoded.rd, result);
}

/// @author Codex
void Cpu::execute_tst(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  set_nz(read_reg(decoded.rn) & operand2(decoded, carry));
  set_carry_flag(carry);
}

/// @author Codex
void Cpu::execute_mvn(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  const std::uint32_t result = ~operand2(decoded, carry);
  write_reg(decoded.rd, result);
  if(decoded.set_flags){
    set_nz(result);
    set_carry_flag(carry);
  }
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_ands_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rn & rm;

  write_reg(decoded.rn, result);
  
  set_negative_flag((result >> 31) & 0x1U);
  set_zero_flag(result == 0);
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_bitwise_xor_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rn ^ rm;
  
  write_reg(decoded.rn, result);
  
  set_negative_flag((result >> 31) & 0x1U);
  set_zero_flag(result == 0);
} // Codex added the missing closing brace.


/// @author Alex Bendezu
void Cpu::execute_thumb16_bitwise_or(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t rn = read_reg(decoded.rn);
  const std::uint32_t rm = read_reg(decoded.rm);
  const std::uint32_t result = rm | rn;

  write_reg(decoded.rn, result);

  set_negative_flag((result >> 31U) & 0x1U);
  set_zero_flag(result == 0);
}

/// @author Alex Bendezu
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

/// @author Alex Bendezu
void Cpu::execute_thumb16_special_add_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t result = read_reg(decoded.rd) + read_reg(decoded.rm);
  write_reg(decoded.rd, result);
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_special_mov_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t value = read_reg(decoded.rm);
  write_reg(decoded.rd, value);
}

/// @author Alex Bendezu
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


/// @author Alex Bendezu
void Cpu::execute_thumb16_special_blx_reg(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t new_lr = read_reg(Register::PC) | 1U;
  const std::uint32_t target = read_reg(decoded.rm);
  if((target & 1U) == 0U)
    throw std::runtime_error("Invalid Thumb branch target");

  write_reg(Register::LR, new_lr);
  const std::uint32_t new_pc = target & ~1U;
  write_reg(Register::PC, new_pc);
}

/// @author Alex Bendezu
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

/// @author Alex Bendezu
void Cpu::execute_thumb16_sp_add_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t new_sp = read_reg(Register::SP) + static_cast<std::uint32_t>(decoded.imm);
  write_reg(Register::SP, new_sp);
}

/// @author Alex Bendezu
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

/// @author Alex Bendezu
void Cpu::execute_thumb16_add_rd_sp_imm(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t result = read_reg(Register::SP) + static_cast<std::uint32_t>(decoded.imm);
  write_reg(decoded.rd, result);
} 

/// @author Codex
bool Cpu::condition_passed(std::uint8_t cond) const{
  const bool n = read_negative_flag();
  const bool z = read_zero_flag();
  const bool c = read_carry_flag();
  const bool v = read_overflow_flag();
  switch(cond){
    case 0x0: return z;
    case 0x1: return !z;
    case 0x2: return c;
    case 0x3: return !c;
    case 0x4: return n;
    case 0x5: return !n;
    case 0x6: return v;
    case 0x7: return !v;
    case 0x8: return c && !z;
    case 0x9: return !c || z;
    case 0xA: return n == v;
    case 0xB: return n != v;
    case 0xC: return !z && n == v;
    case 0xD: return z || n != v;
    default: return cond == 0xE;
  }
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
    // Added by Codex for SVC and the remaining condition codes.
    case 0xF:
      decoded.imm = ir_ & 0xFFU;
      decoded.execute = &Cpu::execute_thumb16_svc;
      out << "svc #" << decoded.imm;
      decoded.instr = out.str();
      break;
    case 0x4: case 0x5: case 0x6: case 0x7:
    case 0x8: case 0x9: case 0xB: case 0xC:
      decoded.opcode = cond;
      decoded.execute = &Cpu::execute_cond_branch;
      out << "b" << conditions[cond] << " #" << decoded.imm;
      decoded.instr = out.str();
      break;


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

/// @author Alex Bendezu
void Cpu::execute_thumb16_cond_branch_beq(const DecodedInstruction& decoded, Memory& memory){
  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_zero_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_cond_branch_bne(const DecodedInstruction& decoded, Memory& memory){
  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(!read_zero_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_cond_branch_bcs(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_carry_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_cond_branch_bcc(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(!read_carry_flag())
    write_reg(Register::PC,static_cast<std::uint32_t>(target));
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_cond_branch_ble(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_zero_flag() || read_negative_flag() != read_overflow_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_cond_branch_bge(const DecodedInstruction& decoded, Memory& memory){

  std::int64_t target = static_cast<std::int64_t>(regs_[static_cast<std::size_t>(Register::PC)]) + 2 + static_cast<std::int64_t>(decoded.imm);
  if(read_negative_flag() == read_overflow_flag())
    write_reg(Register::PC, static_cast<std::uint32_t>(target));
}

/// @author Codex
void Cpu::execute_cond_branch(const DecodedInstruction& decoded, Memory& memory){
  if(condition_passed(decoded.opcode)){
    const std::uint32_t pc = read_reg(Register::PC) + (decoded.size == 16 ? 2U : 0U);
    write_reg(Register::PC, pc + decoded.imm);
  }
}

void Cpu::decode_thumb16_logical_shift_left(DecodedInstruction& decoded){

  const std::uint16_t opcode = (ir_ >> 11) & 0x1FU;
  const std::uint16_t imm5 = (ir_ >> 6) & 0x1FU;
  const std::uint16_t rm = (ir_ >> 3) & 0x7U;
  const std::uint16_t rd = ir_ & 0x7U;

  decoded.opcode = opcode;
  decoded.imm = (imm5 == 0) ? 32 : static_cast<std::int32_t>(imm5);
  decoded.rm = static_cast<Register>(rm);
  decoded.rd = static_cast<Register>(rd);

  std::ostringstream out;
  out << "lsls " << register_names[static_cast<std::size_t>(rd)] << ", " << register_names[static_cast<std::size_t>(rm)] 
      << " #0x" << std::hex << static_cast<unsigned int>(imm5);
  decoded.instr = out.str();
  decoded.size = 16;
  decoded.execute = &Cpu::execute_thumb16_logical_shift_left;
}

/// @author Alex Bendezu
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

/// @author Alex Bendezu
void Cpu::execute_thumb16_logical_shift_right(const DecodedInstruction& decoded, Memory& memory){
  const std::uint64_t rm = static_cast<std::uint64_t>(read_reg(decoded.rm));
  const std::uint64_t result = rm >> static_cast<std::uint64_t>(decoded.imm);
  write_reg(decoded.rd, static_cast<std::uint32_t>(result));

  set_negative_flag((static_cast<std::uint32_t>(result) >> 31U) != 0U);
  set_zero_flag(static_cast<std::uint32_t>(result) == 0U);
  set_carry_flag((rm >>(decoded.imm - 1)) & 0x1U);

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

/// @author Alex Bendezu
void Cpu::execute_thumb16_str_reg_byte(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + static_cast<std::uint32_t>(decoded.imm);
  const std::uint8_t value = static_cast<std::uint8_t>(read_reg(decoded.rm));
  memory.write_8bit(addr, value);
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_ldr_reg_byte(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + static_cast<std::uint32_t>(decoded.imm);
  const std::uint8_t value = memory.read_8bit(addr);
  write_reg(decoded.rm, static_cast<std::uint32_t>(value));
}

void Cpu::decode_thumb16_arith_shift_right(DecodedInstruction& decoded){
  const std::uint16_t opcode = (ir_ >> 11) & 0x1FU;
  const std::uint16_t imm5 = (ir_ >> 6) & 0x1FU;
  const std::uint16_t rm = (ir_ >> 3) & 0x7U;
  const std::uint16_t rd = ir_ & 0x7U;

  decoded.opcode = opcode;
  decoded.imm = (imm5 == 0) ? 32 : static_cast<std::int32_t>(imm5);
  decoded.rm = static_cast<Register>(rm);
  decoded.rd = static_cast<Register>(rd);

  std::ostringstream out;
  // Codex fixed the register cast.
  out << "asrs " << register_names[static_cast<std::size_t>(rd)] << ", " << register_names[static_cast<std::size_t>(rm)]
      << ", " << "#0x" << std::hex << static_cast<unsigned int>(imm5);


  decoded.instr = out.str();
  decoded.execute = &Cpu::execute_thumb16_arith_shift_right;
  decoded.size = 16;
}

/// @author Alex Bendezu
void Cpu::execute_thumb16_arith_shift_right(const DecodedInstruction& decoded, Memory& memory){
  const std::int32_t rm = read_reg(decoded.rm);
  const std::int64_t result = static_cast<std::uint64_t>(rm) >> decoded.imm;

  set_negative_flag((result >> 31) & 0x1U);
  set_zero_flag(result == 0);
  set_carry_flag((rm >>(decoded.imm - 1)) & 0x1U);

  write_reg(decoded.rd, result);
}

void Cpu::decode_thumb32_branch_group(DecodedInstruction& decoded){
  const std::uint16_t first_halfword = static_cast<std::uint16_t>(ir_ >> 16U);
  const std::uint16_t second_halfword = static_cast<std::uint16_t>(ir_);

  // Added by Codex for immediate data processing.
  if(!(second_halfword & 0x8000U)){
    if(first_halfword & 0x200U)
      decode_thumb32_plain_imm(decoded);
    else
      decode_thumb32_data_processing(decoded);
    return;
  }

  const std::uint16_t op = second_halfword & 0xD000U; // 1101 0000 0000 0000
  const std::uint32_t s = (first_halfword >> 10U) & 0x1U;
  const std::uint8_t j1 = (second_halfword >> 13U) & 0x1U;
  const std::uint8_t j2 = (second_halfword >> 11U) & 0x1U;

  std::ostringstream out;

  switch (op) {
    // Added by Codex for system instructions, B<cond>.W and B.W.
    case 0x8000U: {
      const unsigned cond = (first_halfword >> 6U) & 0xFU;
      if(cond >= 14){
        decode_thumb32_system(decoded);
        return;
      }
      std::uint32_t offset = (s << 20U) | (j2 << 19U) | (j1 << 18U) |
                             ((first_halfword & 63U) << 12U) | ((second_halfword & 0x7FFU) << 1U);
      if(s)
        offset |= 0xFFE00000U;
      decoded.opcode = cond;
      decoded.imm = static_cast<std::int32_t>(offset);
      decoded.execute = &Cpu::execute_cond_branch;
      out << "b" << conditions[cond] << ".w #" << decoded.imm;
      decoded.instr = out.str();
      break;
    }
    case 0x9000U:
    case 0xD000U: {
      decoded.opcode = 14;
      decoded.execute = op == 0xD000U ? &Cpu::execute_thumb32_branch_bl : &Cpu::execute_cond_branch;
  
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

      // Added by Codex to distinguish B.W from BL in the trace.
      out << (op == 0xD000U ? "bl #0x" : "b.w #0x") << std::hex << static_cast<unsigned int>(decoded.imm);
      decoded.instr = out.str();
      break;
    }
    default:
      break;
  }
  decoded.size = 32;
}

/// @author Alex Bendezu
void Cpu::execute_thumb32_branch_bl(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t arch_pc = regs_[static_cast<std::size_t>(Register::PC)];

  const std::int64_t target = static_cast<std::int64_t>(arch_pc) + static_cast<std::int64_t>(decoded.imm);
  write_reg(Register::LR, arch_pc | 1U);
  write_reg(Register::PC,static_cast<uint32_t>(target));
}

void Cpu::decode_thumb32_load_store_multiple(DecodedInstruction& decoded){
  // Added by Codex. The six-bit prefix covers E8xx through EBxx.
  if(ir_ & (1U << 25U)){
    decode_thumb32_data_processing(decoded);
    return;
  }
  if(ir_ & (1U << 22U)){
    decode_thumb32_exclusive(decoded);
    return;
  }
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
      // Added by Codex
      decoded.execute = &Cpu::execute_load_store_multiple;
      decoded.opcode = 1;
      out << "ldmia.w ";
    }
  }else if(op == 0b10){
    // Added by Codex for STMDB and LDMDB.
    decoded.execute = &Cpu::execute_load_store_multiple;
    decoded.opcode = 2U | op_stlb;
    out << (op_stlb ? "ldmdb " : "stmdb ");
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

/// @author Alex Bendezu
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

/// @author Codex
void Cpu::decode_thumb32_register_group(DecodedInstruction& decoded){
  const unsigned op = (ir_ >> 16U) & 0xFFF0U;
  const unsigned op2 = (ir_ >> 4U) & 0xFU;
  if((ir_ & 0xF000U) != 0xF000U)
    return;

  decoded.opcode = op;
  decoded.size = 32;
  decoded.rd = static_cast<Register>((ir_ >> 8U) & 0xFU);
  decoded.rn = static_cast<Register>((ir_ >> 16U) & 0xFU);
  decoded.rm = static_cast<Register>(ir_ & 0xFU);
  std::ostringstream out;
  bool unary = false;
  if(op == 0xFB00U && op2 == 0){
    decoded.execute = &Cpu::execute_mul;
    out << "mul";
  }else if((op == 0xFB90U || op == 0xFBB0U) && op2 == 15){
    decoded.execute = &Cpu::execute_thumb32_div;
    out << (op == 0xFB90U ? "sdiv" : "udiv");
  }else if(op <= 0xFA70U && op2 == 0){
    static constexpr std::string_view names[] = {"lsl", "lsr", "asr", "ror"};
    decoded.shift_type = (op >> 5U) & 3U;
    decoded.set_flags = op & 0x10U;
    decoded.execute = &Cpu::execute_shift_reg;
    out << names[decoded.shift_type] << (decoded.set_flags ? "s.w" : ".w");
  }else if(op == 0xFAB0U && op2 == 8 && decoded.rn == decoded.rm){
    unary = true;
    decoded.execute = &Cpu::execute_thumb32_clz;
    out << "clz";
  }else if(op == 0xFA90U && op2 == 10 && decoded.rn == decoded.rm){
    unary = true;
    decoded.execute = &Cpu::execute_thumb32_rbit;

    out << "rbit";
  }else if((op == 0xFA00U || op == 0xFA10U || op == 0xFA40U || op == 0xFA50U) &&
           decoded.rn == Register::PC && (op2 & 12U) == 8U){
    // Match the narrow extension opcodes: unsigned bit followed by byte bit.
    decoded.opcode = ((op >> 3U) & 2U) | ((op >> 6U) & 1U);
    decoded.shift_amount = (op2 & 3U) * 8U;
    decode_extend(decoded);
    return;
  }else{
    return;
  }
  out << " " << reg_name(decoded.rd) << ", ";
  if(!unary)
    out << reg_name(decoded.rn) << ", ";
  out << reg_name(decoded.rm);
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_thumb32_clz(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t value = read_reg(decoded.rm);
  unsigned count = 0;
  for(std::uint32_t mask = 0x80000000U; mask && !(value & mask); mask >>= 1U)
    count++;
  write_reg(decoded.rd, count);
}

/// @author Codex
void Cpu::execute_thumb32_rbit(const DecodedInstruction& decoded, Memory& memory){
  std::uint32_t value = read_reg(decoded.rm);
  std::uint32_t result = 0;
  for(unsigned i = 0; i < 32; i++){
    result = (result << 1U) | (value & 1U);
    value >>= 1U;
  }
  write_reg(decoded.rd, result);
}

/// @author Codex
void Cpu::decode_extend(DecodedInstruction& decoded){
  static constexpr std::string_view names[] = {"sxth", "sxtb", "uxth", "uxtb"};
  decoded.execute = &Cpu::execute_extend;
  std::ostringstream out;
  out << names[decoded.opcode] << " " << reg_name(decoded.rd) << ", " << reg_name(decoded.rm);
  if(decoded.shift_amount)
    out << ", ror #" << unsigned(decoded.shift_amount);
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_extend(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t value = rotate_right(read_reg(decoded.rm), decoded.shift_amount);
  switch(decoded.opcode){
    case 0: write_reg(decoded.rd, static_cast<std::int16_t>(value)); break;
    case 1: write_reg(decoded.rd, static_cast<std::int8_t>(value)); break;
    case 2: write_reg(decoded.rd, value & 0xFFFFU); break;
    case 3: write_reg(decoded.rd, value & 0xFFU); break;
  }
}

/// @author Codex
void Cpu::decode_thumb32_plain_imm(DecodedInstruction& decoded){
  const unsigned op = (ir_ >> 16U) & 0xFBF0U;
  const unsigned imm3 = (ir_ >> 12U) & 7U;
  decoded.size = 32;
  decoded.rd = static_cast<Register>((ir_ >> 8U) & 0xFU);
  decoded.rn = static_cast<Register>((ir_ >> 16U) & 0xFU);
  decoded.opcode = op;
  std::ostringstream out;
  if(op == 0xF240U || op == 0xF2C0U){
    decoded.imm = ((ir_ >> 4U) & 0xF000U) | ((ir_ >> 15U) & 0x800U) | (imm3 << 8U) | (ir_ & 0xFFU);
    decoded.execute = &Cpu::execute_thumb32_mov_imm;
    out << (op == 0xF240U ? "movw " : "movt ") << reg_name(decoded.rd) << ", #0x" << std::hex << decoded.imm;
  }else if((ir_ & 0x04000020U) == 0 && (op == 0xF340U || op == 0xF3C0U || op == 0xF360U)){
    const unsigned lsb = (imm3 << 2U) | ((ir_ >> 6U) & 3U);
    const unsigned field = ir_ & 31U;
    const bool insert = op == 0xF360U;
    if(insert ? field < lsb : field + lsb >= 32)
      throw std::runtime_error("Invalid bit field");
    decoded.shift_amount = lsb;
    decoded.width = insert ? field - lsb + 1 : field + 1;
    decoded.execute = &Cpu::execute_thumb32_bitfield;
    const bool clear = insert && decoded.rn == Register::PC;
    out << (insert ? (clear ? "bfc " : "bfi ") : (op == 0xF340U ? "sbfx " : "ubfx "));
    out << reg_name(decoded.rd) << ", ";
    if(!clear)
      out << reg_name(decoded.rn) << ", ";
    out << "#" << lsb << ", #" << unsigned(decoded.width);
  }
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_thumb32_mov_imm(const DecodedInstruction& decoded, Memory& memory){
  std::uint32_t result = decoded.imm;
  if(decoded.opcode == 0xF2C0U)
    result = (result << 16U) | (read_reg(decoded.rd) & 0xFFFFU);
  write_reg(decoded.rd, result);
}

/// @author Codex
void Cpu::execute_thumb32_bitfield(const DecodedInstruction& decoded, Memory& memory){
  const unsigned lsb = decoded.shift_amount;
  const std::uint32_t mask = 0xFFFFFFFFU >> (32U - decoded.width);
  const std::uint32_t source = decoded.rn == Register::PC ? 0 : read_reg(decoded.rn);
  std::uint32_t result;
  if(decoded.opcode == 0xF360U){
    result = (read_reg(decoded.rd) & ~(mask << lsb)) | ((source & mask) << lsb);
  }else{
    result = (source >> lsb) & mask;
    if(decoded.opcode == 0xF340U && (result & (1U << (decoded.width - 1U))))
      result |= ~mask;
  }
  write_reg(decoded.rd, result);
}

/// @author Codex
void Cpu::decode_thumb32_data_processing(DecodedInstruction& decoded){
  if(ir_ & 0x8000U)
    return;
  decoded.size = 32;
  decoded.opcode = (ir_ >> 21U) & 0xFU;
  decoded.set_flags = ir_ & (1U << 20U);
  decoded.rd = static_cast<Register>((ir_ >> 8U) & 0xFU);
  decoded.rn = static_cast<Register>((ir_ >> 16U) & 0xFU);
  decoded.rm = static_cast<Register>(ir_ & 0xFU);
  decoded.immediate = (ir_ >> 28U) == 0xFU;
  const unsigned imm3 = (ir_ >> 12U) & 7U;
  if(decoded.immediate){
    // ThumbExpandImm: repeated bytes or a rotated byte with an implicit high bit.
    const unsigned imm12 = ((ir_ >> 15U) & 0x800U) | (imm3 << 8U) | (ir_ & 0xFFU);
    const unsigned byte = imm12 & 0xFFU;
    if(imm12 < 1024){
      static constexpr std::uint32_t patterns[] = {1, 0x10001U, 0x1000100U, 0x1010101U};
      decoded.imm = byte * patterns[imm12 >> 8U];
    }else{
      decoded.shift_amount = imm12 >> 7U;
      decoded.imm = rotate_right(0x80U | (byte & 0x7FU), decoded.shift_amount);
    }
  }else{
    decoded.shift_type = (ir_ >> 4U) & 3U;
    decoded.shift_amount = (imm3 << 2U) | ((ir_ >> 6U) & 3U);
    if(!decoded.shift_amount && (decoded.shift_type == 1 || decoded.shift_type == 2))
      decoded.shift_amount = 32;
  }

  static constexpr std::string_view shifts[] = {"lsl", "lsr", "asr", "ror"};
  std::ostringstream out;
  switch(decoded.opcode){
    case 0:
      if(decoded.rd != Register::PC || !decoded.set_flags)
        return;
      decoded.execute = &Cpu::execute_tst;
      out << "tst.w " << reg_name(decoded.rn) << ", ";
      break;
    case 2:
      if(decoded.rn != Register::PC || decoded.immediate)
        return;
      decoded.execute = &Cpu::execute_thumb32_shift_imm;
      out << (decoded.shift_type == 3 && !decoded.shift_amount ? "rrx" : shifts[decoded.shift_type])
          << (decoded.set_flags ? "s.w " : ".w ") << reg_name(decoded.rd) << ", " << reg_name(decoded.rm);
      if(decoded.shift_amount || decoded.shift_type != 3)
        out << ", #" << unsigned(decoded.shift_amount);
      decoded.instr = out.str();
      return;
    case 3:
      if(decoded.rn != Register::PC)
        return;
      decoded.execute = &Cpu::execute_mvn;
      out << (decoded.set_flags ? "mvns.w " : "mvn.w ") << reg_name(decoded.rd) << ", ";
      break;
    case 10: case 11: case 14:
      if(decoded.opcode == 10){
        decoded.execute = &Cpu::execute_adc;
        out << "adc";
      }else if(decoded.opcode == 11){
        decoded.execute = &Cpu::execute_sbc;
        out << "sbc";
      }else{
        decoded.execute = &Cpu::execute_rsb;
        out << "rsb";
      }
      out << (decoded.set_flags ? "s.w " : ".w ") << reg_name(decoded.rd) << ", " << reg_name(decoded.rn) << ", ";
      break;
    default: return;
  }
  if(decoded.immediate){
    out << "#0x" << std::hex << static_cast<std::uint32_t>(decoded.imm);
  }else{
    out << reg_name(decoded.rm);
    if(decoded.shift_amount)
      out << ", " << shifts[decoded.shift_type] << " #" << unsigned(decoded.shift_amount);
    else if(decoded.shift_type == 3)
      out << ", rrx";
  }
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_thumb32_shift_imm(const DecodedInstruction& decoded, Memory& memory){
  bool carry = read_carry_flag();
  const std::uint32_t result = operand2(decoded, carry);
  write_reg(decoded.rd, result);
  if(decoded.set_flags){
    set_nz(result);
    set_carry_flag(carry);
  }
}

/// @author Codex
void Cpu::decode_thumb16_misc_group(DecodedInstruction& decoded){
  decoded.size = 16;
  std::ostringstream out;
  if((ir_ & 0xFF00U) == 0xB000U){
    decode_thumb16_sp_add_sub_group(decoded);
    return;
  }
  if((ir_ & 0xFE00U) == 0xB400U){
    decode_thumb16_push_misc_group(decoded);
    return;
  }
  if((ir_ & 0xFE00U) == 0xBC00U){
    decode_thumb16_pop_misc_group(decoded);
    return;
  }
  if((ir_ & 0xFF00U) == 0xB200U){
    decoded.opcode = (ir_ >> 6U) & 3U;
    decoded.rd = static_cast<Register>(ir_ & 7U);
    decoded.rm = static_cast<Register>((ir_ >> 3U) & 7U);
    decode_extend(decoded);
    return;
  }
  if((ir_ & 0xF500U) == 0xB100U){
    decoded.opcode = (ir_ >> 11U) & 1U;
    decoded.rn = static_cast<Register>(ir_ & 7U);
    decoded.imm = ((ir_ >> 3U) & 0x40U) | ((ir_ >> 2U) & 0x3EU);
    decoded.execute = &Cpu::execute_thumb16_compare_branch;
    out << (decoded.opcode ? "cbnz " : "cbz ") << reg_name(decoded.rn) << ", #" << decoded.imm;
  }else if((ir_ & 0xFFECU) == 0xB660U && (ir_ & 3U)){
    decoded.opcode = (ir_ >> 4U) & 1U;
    decoded.imm = ir_ & 3U;
    decoded.execute = &Cpu::execute_thumb16_cps;
    out << (decoded.opcode ? "cpsid " : "cpsie ");
    if(ir_ & 2U)
      out << "i";
    if(ir_ & 1U)
      out << "f";
  }else if((ir_ & 0xFF00U) == 0xBF00U){
    if(!(ir_ & 0xFU)){
      decoded.opcode = (ir_ >> 4U) & 0xFU;
      decode_hint(decoded);
      return;
    }
    decoded.imm = ir_ & 0xFFU;
    decoded.execute = &Cpu::execute_thumb16_it;
    out << "it";
    const unsigned cond = (ir_ >> 4U) & 0xFU;
    for(unsigned bit = 8; bit > 1 && (ir_ & (bit - 1U)); bit >>= 1U)
      out << (bool(ir_ & bit) == bool(cond & 1U) ? "t" : "e");
    out << " " << conditions[cond];
  }
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_thumb16_compare_branch(const DecodedInstruction& decoded, Memory& memory){
  if((read_reg(decoded.rn) != 0) == bool(decoded.opcode))
    write_reg(Register::PC, read_reg(Register::PC) + 2U + decoded.imm);
}

/// @author Codex
void Cpu::execute_thumb16_it(const DecodedInstruction& decoded, Memory& memory){
  it_state_ = static_cast<std::uint8_t>(decoded.imm);
}

/// @author Codex
void Cpu::execute_thumb16_cps(const DecodedInstruction& decoded, Memory& memory){
  if(!ipsr_ && (control_ & 1U))
    return;
  if(decoded.imm & 2U)
    primask_ = decoded.opcode;
  if(decoded.imm & 1U)
    faultmask_ = decoded.opcode;
}

/// @author Codex
void Cpu::decode_hint(DecodedInstruction& decoded){
  static constexpr std::string_view names[] = {"nop", "yield", "wfe", "wfi", "sev"};
  if(decoded.opcode < 5){
    decoded.instr = names[decoded.opcode];
    decoded.execute = &Cpu::execute_hint;
  }
}

/// @author Codex
void Cpu::execute_hint(const DecodedInstruction& decoded, Memory& memory){
  switch(decoded.opcode){
    case 2:
      if(!event_)
        wait_state_ = WaitState::Event;
      event_ = false;
      break;
    case 3:
      wait_state_ = WaitState::Interrupt;
      break;
    case 4:
      signal_event();
      break;
    default: break; // NOP and YIELD on a single core
  }
}

/// @author Codex
void Cpu::signal_event(){
  if(wait_state_ == WaitState::Event)
    wait_state_ = WaitState::Running;
  else
    event_ = true;
}

/// @author Codex
void Cpu::signal_interrupt(){
  wait_state_ = WaitState::Running;
}

/// @author Codex
void Cpu::decode_thumb16_stmia(DecodedInstruction& decoded){
  decoded.size = 16;
  decoded.rn = static_cast<Register>((ir_ >> 8U) & 7U);
  decoded.write_back = true;
  decoded.opcode = 0; // Store, increment after
  decoded.reg_list = ir_ & 0xFFU;
  decoded.execute = &Cpu::execute_load_store_multiple;
  std::ostringstream out;
  out << "stmia " << reg_name(decoded.rn) << "!, {";
  bool first = true;
  for(unsigned i = 0; i < 8; i++){
    if(decoded.reg_list & (1U << i)){
      if(!first)
        out << ", ";
      out << register_names[i];
      first = false;
    }
  }
  out << "}";
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_load_store_multiple(const DecodedInstruction& decoded, Memory& memory){
  // Bit 0 selects load, bit 1 selects decrement before.
  const bool load = decoded.opcode & 1U;
  const bool decrement = decoded.opcode & 2U;
  const std::uint32_t base = read_reg(decoded.rn);
  const unsigned bytes = 4U * std::bitset<16>(decoded.reg_list).count();
  std::uint32_t addr = decrement ? base - bytes : base;
  if(!load)
    invalidate_exclusive(addr, bytes);

  std::uint32_t target = 0;
  for(unsigned i = 0; i < 16; i++){
    if(!(decoded.reg_list & (1U << i)))
      continue;
    const Register reg = static_cast<Register>(i);
    if(!load)
      memory.write_32bit(addr, read_reg(reg));
    else if(reg == Register::PC)
      target = memory.read_32bit(addr);
    else
      write_reg(reg, memory.read_32bit(addr));
    addr += 4;
  }
  if(decoded.write_back)
    write_reg(decoded.rn, decrement ? base - bytes : base + bytes);
  if(load && (decoded.reg_list & 0x8000U))
    branch_exchange(target, memory);
}

/// @author Codex
void Cpu::decode_thumb16_load_store(DecodedInstruction& decoded){
  decoded.size = 16;
  decoded.rd = static_cast<Register>(ir_ & 7U);
  decoded.rn = static_cast<Register>((ir_ >> 3U) & 7U);
  decoded.immediate = ir_ & 0x8000U;
  if(decoded.immediate){
    decoded.opcode = (ir_ & 0x800U) ? 5 : 1;
    decoded.imm = ((ir_ >> 6U) & 31U) << 1U;
  }else{
    decoded.opcode = (ir_ >> 9U) & 7U;
    decoded.rm = static_cast<Register>((ir_ >> 6U) & 7U);
  }
  decode_load_store(decoded);
}

/// @author Codex
void Cpu::decode_thumb32_load_store(DecodedInstruction& decoded){
  // FAxx and FBxx share the F8xx and F9xx handler table entry.
  if(ir_ & (1U << 25U)){
    decode_thumb32_register_group(decoded);
    return;
  }
  // Map wide transfers to the Thumb-16 register-offset operation numbers.
  const unsigned op = (ir_ >> 20U) & 0x17U;
  switch(op){
    case 0x00: decoded.opcode = 2; break; // STRB
    case 0x01: decoded.opcode = 6; break; // LDRB
    case 0x02: decoded.opcode = 1; break; // STRH
    case 0x03: decoded.opcode = 5; break; // LDRH
    case 0x04: decoded.opcode = 0; break; // STR
    case 0x05: decoded.opcode = 4; break; // LDR
    case 0x11: decoded.opcode = 3; break; // LDRSB
    case 0x13: decoded.opcode = 7; break; // LDRSH
    default: return;
  }

  decoded.size = 32;
  decoded.rd = static_cast<Register>((ir_ >> 12U) & 0xFU);
  decoded.rn = static_cast<Register>((ir_ >> 16U) & 0xFU);
  if(decoded.rd == Register::PC && decoded.opcode != 4)
    return;
  decoded.immediate = true;
  if((ir_ & (1U << 23U)) || decoded.rn == Register::PC){
    decoded.imm = ir_ & 0xFFFU;
    if(!(ir_ & (1U << 23U)))
      decoded.imm = -decoded.imm;
  }else if(ir_ & 0x800U){
    decoded.post_index = !(ir_ & 0x400U);
    decoded.write_back = ir_ & 0x100U;
    if(decoded.post_index && !decoded.write_back)
      return;
    decoded.imm = ir_ & 0xFFU;
    if(!(ir_ & 0x200U))
      decoded.imm = -decoded.imm;
  }else{
    if(ir_ & 0xFC0U)
      return;
    decoded.immediate = false;
    decoded.rm = static_cast<Register>(ir_ & 0xFU);
    decoded.shift_amount = (ir_ >> 4U) & 3U;
  }
  decode_load_store(decoded);
}

/// @author Codex
void Cpu::decode_load_store(DecodedInstruction& decoded){
  static constexpr std::string_view names[] = {"str", "strh", "strb", "ldrsb", "ldr", "ldrh", "ldrb", "ldrsh"};
  decoded.execute = &Cpu::execute_load_store;
  std::ostringstream out;
  out << names[decoded.opcode] << " " << reg_name(decoded.rd) << ", [" << reg_name(decoded.rn);
  if(decoded.post_index)
    out << "]";
  if(decoded.immediate){
    out << ", #" << decoded.imm;
  }else{
    out << ", " << reg_name(decoded.rm);
    if(decoded.shift_amount)
      out << ", lsl #" << unsigned(decoded.shift_amount);
  }
  if(!decoded.post_index)
    out << (decoded.write_back ? "]!" : "]");
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_load_store(const DecodedInstruction& decoded, Memory& memory){
  std::uint32_t base = read_reg(decoded.rn);
  if(decoded.rn == Register::PC)
    base &= ~3U;
  const std::uint32_t offset = decoded.immediate ? static_cast<std::uint32_t>(decoded.imm)
                                                : read_reg(decoded.rm) << decoded.shift_amount;
  const std::uint32_t addr = decoded.post_index ? base : base + offset;
  std::uint32_t value = read_reg(decoded.rd);
  switch(decoded.opcode){
    case 0:
      invalidate_exclusive(addr, 4);
      memory.write_32bit(addr, value);
      break;
    case 1:
      invalidate_exclusive(addr, 2);
      memory.write_16bit(addr, static_cast<std::uint16_t>(value));
      break;
    case 2:
      invalidate_exclusive(addr, 1);
      memory.write_8bit(addr, static_cast<std::uint8_t>(value));
      break;
    case 3: value = static_cast<std::int8_t>(memory.read_8bit(addr)); break;
    case 4: value = memory.read_32bit(addr); break;
    case 5: value = memory.read_16bit(addr); break;
    case 6: value = memory.read_8bit(addr); break;
    case 7: value = static_cast<std::int16_t>(memory.read_16bit(addr)); break;
  }
  if(decoded.write_back)
    write_reg(decoded.rn, base + offset);
  if(decoded.opcode >= 3){
    if(decoded.rd == Register::PC)
      branch_exchange(value, memory);
    else
      write_reg(decoded.rd, value);
  }
}

/// @author Codex
void Cpu::check_store(const DecodedInstruction& decoded){
  if(decoded.execute == &Cpu::execute_thumb16_str_word_imm)
    invalidate_exclusive(read_reg(decoded.rn) + decoded.imm, 4);
  else if(decoded.execute == &Cpu::execute_thumb16_str_reg_byte)
    invalidate_exclusive(read_reg(decoded.rn) + decoded.imm, 1);
  else if(decoded.execute == &Cpu::execute_thumb32_stmia || decoded.execute == &Cpu::execute_thumb16_push){
    const unsigned bytes = 4U * std::bitset<16>(decoded.reg_list).count();
    const bool push = decoded.execute == &Cpu::execute_thumb16_push;
    invalidate_exclusive(push ? read_reg(Register::SP) - bytes : read_reg(decoded.rn), bytes);
  }
}

/// @author Codex
void Cpu::invalidate_exclusive(std::uint32_t addr, unsigned size){
  if(exclusive_valid_ && addr < exclusive_addr_ + 4U && exclusive_addr_ < addr + size)
    exclusive_valid_ = false;
}

/// @author Codex
void Cpu::decode_thumb32_exclusive(DecodedInstruction& decoded){
  if((ir_ & 0xFFE00000U) != 0xE8400000U)
    return;
  const bool load = ir_ & (1U << 20U);
  if(load && (ir_ & 0xF00U) != 0xF00U)
    return;
  decoded.size = 32;
  decoded.rn = static_cast<Register>((ir_ >> 16U) & 0xFU);
  decoded.rm = static_cast<Register>((ir_ >> 12U) & 0xFU);
  decoded.rd = static_cast<Register>((ir_ >> 8U) & 0xFU);
  decoded.imm = (ir_ & 0xFFU) << 2U;
  decoded.execute = load ? &Cpu::execute_thumb32_ldrex : &Cpu::execute_thumb32_strex;
  std::ostringstream out;
  if(load)
    out << "ldrex ";
  else
    out << "strex " << reg_name(decoded.rd) << ", ";
  out << reg_name(decoded.rm) << ", [" << reg_name(decoded.rn) << ", #" << decoded.imm << "]";
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_thumb32_ldrex(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + decoded.imm;
  if(addr & 3U)
    throw std::runtime_error("Unaligned LDREX");
  write_reg(decoded.rm, memory.read_32bit(addr));
  exclusive_addr_ = addr;
  exclusive_valid_ = true;
}

/// @author Codex
void Cpu::execute_thumb32_strex(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t addr = read_reg(decoded.rn) + decoded.imm;
  if(addr & 3U)
    throw std::runtime_error("Unaligned STREX");
  const bool success = exclusive_valid_ && addr == exclusive_addr_;
  exclusive_valid_ = false;
  if(success)
    memory.write_32bit(addr, read_reg(decoded.rm));
  write_reg(decoded.rd, success ? 0 : 1);
}

/// @author Codex
void Cpu::decode_thumb32_system(DecodedInstruction& decoded){
  decoded.size = 32;
  std::ostringstream out;
  if((ir_ & 0xFFFFFFF0U) == 0xF3AF8000U){
    decoded.opcode = ir_ & 0xFU;
    decode_hint(decoded);
    return;
  }
  if((ir_ & 0xFFFFFF00U) == 0xF3BF8F00U){
    decoded.opcode = (ir_ >> 4U) & 0xFU;
    switch(decoded.opcode){
      case 2: out << "clrex"; break;
      case 4: out << "dsb"; break;
      case 5: out << "dmb"; break;
      case 6: out << "isb"; break;
      default: return;
    }
    decoded.execute = &Cpu::execute_thumb32_barrier;
  }else{
    static constexpr std::string_view names[] = {
      "apsr", "iapsr", "eapsr", "xpsr", "", "ipsr", "epsr", "iepsr",
      "msp", "psp", "", "", "", "", "", "",
      "primask", "basepri", "basepri_max", "faultmask", "control"
    };
    decoded.opcode = ir_ & 0xFFU;
    if(decoded.opcode > 20 || names[decoded.opcode].empty())
      return;
    if((ir_ & 0xFFFFF000U) == 0xF3EF8000U){
      decoded.rd = static_cast<Register>((ir_ >> 8U) & 0xFU);
      decoded.execute = &Cpu::execute_thumb32_mrs;
      out << "mrs " << reg_name(decoded.rd) << ", " << names[decoded.opcode];
    }else if((ir_ & 0xFFF0F300U) == 0xF3808000U){
      decoded.rn = static_cast<Register>((ir_ >> 16U) & 0xFU);
      decoded.imm = (ir_ >> 10U) & 3U;
      decoded.execute = &Cpu::execute_thumb32_msr;
      out << "msr " << names[decoded.opcode] << ", " << reg_name(decoded.rn);
    }
  }
  decoded.instr = out.str();
}

/// @author Codex
void Cpu::execute_thumb32_barrier(const DecodedInstruction& decoded, Memory& memory){
  // DMB, DSB and ISB are already satisfied. Memory is synchronous and
  // the next instruction is fetched only after this handler returns.
  if(decoded.opcode == 2)
    exclusive_valid_ = false;
}

/// @author Codex
void Cpu::select_stack(bool process){
  if(process != bool(control_ & 2U)){
    std::swap(regs_[static_cast<std::size_t>(Register::SP)], inactive_sp_);
    control_ ^= 2U;
  }
}

/// @author Codex
void Cpu::execute_thumb32_mrs(const DecodedInstruction& decoded, Memory& memory){
  const bool privileged = ipsr_ || !(control_ & 1U);
  std::uint32_t value = 0;
  // EPSR bits read as zero through MRS.
  if(decoded.opcode < 8){
    if(!(decoded.opcode & 4U))
      value = flags_;
    if(decoded.opcode & 1U)
      value |= ipsr_;
  }else if(decoded.opcode == 20){
    value = control_;
  }else if(privileged){
    switch(decoded.opcode){
      case 8: value = (control_ & 2U) ? inactive_sp_ : read_reg(Register::SP); break;
      case 9: value = (control_ & 2U) ? read_reg(Register::SP) : inactive_sp_; break;
      case 16: value = primask_; break;
      case 17: case 18: value = basepri_; break;
      case 19: value = faultmask_; break;
    }
  }
  write_reg(decoded.rd, value);
}

/// @author Codex
void Cpu::execute_thumb32_msr(const DecodedInstruction& decoded, Memory& memory){
  const std::uint32_t value = read_reg(decoded.rn);
  if(decoded.opcode < 4 && (decoded.imm & 2U))
    flags_ = value & 0xF8000000U;
  if(!ipsr_ && (control_ & 1U))
    return;
  switch(decoded.opcode){
    case 8: case 9:
      if((decoded.opcode == 9) == bool(control_ & 2U))
        write_reg(Register::SP, value & ~3U);
      else
        inactive_sp_ = value & ~3U;
      break;
    case 16: primask_ = value & 1U; break;
    case 17: basepri_ = value & 0xFFU; break;
    case 18:
      if((value & 0xFFU) && (!basepri_ || (value & 0xFFU) < basepri_))
        basepri_ = value & 0xFFU;
      break;
    case 19: faultmask_ = value & 1U; break;
    case 20:
      if(!ipsr_)
        select_stack(value & 2U);
      control_ = (control_ & 2U) | (value & 1U);
      break;
  }
}

/// @author Codex
std::uint32_t Cpu::read_xpsr() const{
  return flags_ | (1U << 24U) | ipsr_ | ((it_state_ & 3U) << 25U) | ((it_state_ & 0xFCU) << 8U);
}

/// @author Codex
void Cpu::execute_thumb16_svc(const DecodedInstruction& decoded, Memory& memory){
  // The reset vector table is mapped at the beginning of Flash. SVCall is vector 11.
  if(ipsr_ || primask_ || faultmask_)
    throw std::runtime_error("SVCall requires HardFault escalation");
  const std::uint32_t vector = memory.read_32bit(MemoryMap::Flash::BASE_ADDR + 11U * 4U);
  if(!(vector & 1U))
    throw std::runtime_error("Invalid SVCall vector");

  const std::uint32_t sp = read_reg(Register::SP);
  const std::uint32_t frame = (sp - 32U) & ~7U;
  for(unsigned i = 0; i < 4; i++)
    memory.write_32bit(frame + i * 4U, regs_[i]);
  memory.write_32bit(frame + 16U, read_reg(Register::R12));
  memory.write_32bit(frame + 20U, read_reg(Register::LR));
  memory.write_32bit(frame + 24U, read_reg(Register::PC));
  memory.write_32bit(frame + 28U, read_xpsr() | ((sp & 4U) << 7U));

  write_reg(Register::SP, frame);
  write_reg(Register::LR, (control_ & 2U) ? 0xFFFFFFFDU : 0xFFFFFFF9U);
  select_stack(false);
  ipsr_ = 11;
  it_state_ = 0;
  exclusive_valid_ = false;
  write_reg(Register::PC, vector & ~1U);
}

/// @author Codex
void Cpu::branch_exchange(std::uint32_t target, Memory& memory){
  if(!(target & 1U))
    throw std::runtime_error("Invalid Thumb branch target");
  if(!ipsr_ || (target != 0xFFFFFFF9U && target != 0xFFFFFFFDU)){
    write_reg(Register::PC, target & ~1U);
    return;
  }

  // Basic exception frame returning to Thread mode, using MSP or PSP.
  select_stack(target & 4U);
  const std::uint32_t frame = read_reg(Register::SP);
  const std::uint32_t xpsr = memory.read_32bit(frame + 28U);
  if(!(xpsr & (1U << 24U)))
    throw std::runtime_error("Invalid exception return state");
  for(unsigned i = 0; i < 4; i++)
    regs_[i] = memory.read_32bit(frame + i * 4U);
  write_reg(Register::R12, memory.read_32bit(frame + 16U));
  write_reg(Register::LR, memory.read_32bit(frame + 20U));
  write_reg(Register::PC, memory.read_32bit(frame + 24U) & ~1U);
  write_reg(Register::SP, frame + 32U + ((xpsr >> 7U) & 4U));
  flags_ = xpsr & 0xF8000000U;
  it_state_ = ((xpsr >> 25U) & 3U) | ((xpsr >> 8U) & 0xFCU);
  ipsr_ = 0;
  faultmask_ = false;
  exclusive_valid_ = false;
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
