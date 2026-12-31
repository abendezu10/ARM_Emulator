#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <string>
#include <string_view>

#define SIGN(x) ((x >> 31U) & 0x1U)

class Memory;

class Cpu{
  public:

    static constexpr uint32_t NEGATIVE_FLAG_MASK   = 1U << 31; /* N flag */
    static constexpr uint32_t ZERO_FLAG_MASK       = 1U << 30; /* Z flag */
    static constexpr uint32_t CARRY_FLAG_MASK      = 1U << 29; /* C flag */
    static constexpr uint32_t OVERFLOW_FLAG_MASK   = 1U << 28; /* V flag */
    static constexpr uint32_t SATURATION_FLAG_MASK = 1U << 27; /* Q flag */

    static constexpr std::array<std::string_view, 16> register_names = {
      "r0", "r1", "r2", "r3",
      "r4", "r5", "r6", "r7",
      "r8", "r9", "r10", "r11",
      "r12", "sp", "lr", "pc"
    };

    enum class Register : std::uint8_t{
      R0, R1, R2, R3, R4, R5, R6, R7,
      R8, R9, R10, R11, R12, SP, LR, PC
    };

    struct DecodedInstruction;

    using DecodeHandler = void (Cpu::*)(DecodedInstruction&);
    using ExecuteHandler = void (Cpu::*)(const DecodedInstruction&, Memory&);

    
    struct DecodedInstruction{
      std::uint32_t opcode;
      std::int32_t imm;
      std::uint16_t reg_list;
      bool write_back;
      // Added by Codex
      bool set_flags;
      bool immediate;
      bool post_index;
      std::uint8_t shift_type;
      std::uint8_t shift_amount;
      std::uint8_t width;
      std::string instr;
      Register rd;
      Register rm;
      Register rn;
      ExecuteHandler execute;
      std::size_t size; // instruction_size in bytes
    };

    explicit Cpu();
    
    inline uint32_t read_reg(Register reg) const{
      return regs_[static_cast<size_t>(reg)];
    }

    inline bool read_negative_flag() const{
      return flags_ & NEGATIVE_FLAG_MASK;
    }

    inline bool read_zero_flag() const{
      return flags_ & ZERO_FLAG_MASK;
    }

    inline bool read_carry_flag() const{
      return flags_ & CARRY_FLAG_MASK;
    }

    inline bool read_overflow_flag() const{
      return flags_ & OVERFLOW_FLAG_MASK; 
    }

    inline bool read_saturation_flag() const{
      return flags_ & SATURATION_FLAG_MASK;
    }

    void cycle(Memory& memory);

    void reset(Memory& memory);

    // Added by Codex. Call between cycles to wake WFE or WFI.
    void signal_event();
    void signal_interrupt();


  private:
    uint32_t flags_{};
    std::array<DecodeHandler, 64> handler_table_{};
    std::array<uint32_t, 16> regs_{};
    uint32_t ir_{0};
    // Added by Codex
    std::uint8_t it_state_{};
    std::uint8_t ipsr_{};
    std::uint8_t control_{};
    std::uint8_t basepri_{};
    bool primask_{};
    bool faultmask_{};
    std::uint32_t inactive_sp_{};
    std::uint32_t exclusive_addr_{};
    bool exclusive_valid_{};
    bool event_{};
    enum class WaitState { Running, Event, Interrupt };
    WaitState wait_state_{WaitState::Running};

    bool condition_passed(std::uint8_t cond) const;
    std::uint32_t read_xpsr() const;
    void select_stack(bool process);
    void branch_exchange(std::uint32_t target, Memory& memory);
    void check_store(const DecodedInstruction& decoded);
    void invalidate_exclusive(std::uint32_t addr, unsigned size);
    std::uint32_t shift(std::uint32_t value, unsigned type, unsigned amount, bool& carry) const;
    std::uint32_t add_with_carry(std::uint32_t a, std::uint32_t b, bool carry, bool set_flags);
    std::uint32_t operand2(const DecodedInstruction& decoded, bool& carry) const;
    void set_nz(std::uint32_t result);

    inline void write_reg(Register reg, uint32_t value){ 
    regs_[static_cast<size_t>(reg)] = value;
    }

    inline void set_negative_flag(bool value){
      if(value)
        flags_ |= NEGATIVE_FLAG_MASK;
      else
        flags_ &= ~NEGATIVE_FLAG_MASK;
    }

    inline void set_zero_flag(bool value){
      if(value)
        flags_ |= ZERO_FLAG_MASK;
      else
        flags_ &= ~ZERO_FLAG_MASK;
    }

    inline void set_carry_flag(bool value){
      if(value)
        flags_ |= CARRY_FLAG_MASK;
      else
        flags_ &= ~CARRY_FLAG_MASK;
    }

    inline void set_overflow_flag(bool value){
      if(value)
        flags_ |= OVERFLOW_FLAG_MASK;
      else
        flags_ &= ~OVERFLOW_FLAG_MASK;
    }

    inline void set_sat_flag(bool value){
      if(value)
        flags_ |= SATURATION_FLAG_MASK;
      else
        flags_ |= ~SATURATION_FLAG_MASK;
    }
    
    void increment_pc(std::uint8_t instruction_size);

    void increment_sp(std::uint8_t bytes);
    void decrement_sp(std::uint8_t bytes);
    
    void fetch16(Memory& memory);
    void decode_instruction(DecodedInstruction& decoded, std::uint8_t handler_id);
    
    /* movs rd, imm */
    void decode_thumb16_movs_imm(DecodedInstruction& decoded);
    void execute_thumb16_movs_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_ldr_literal(DecodedInstruction& decoded);
    void execute_thumb16_ldr_literal(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_str_word_imm(DecodedInstruction& decoded);
    void execute_thumb16_str_word_imm(const DecodedInstruction& decoded, Memory& memory);

    /* adds Rd, Ra, Rb | subs Rd, Ra, Rb - seems right!*/
    void decode_thumb16_adds_subs_reg_group(DecodedInstruction& decoded);
    void execute_thumb16_adds_regs(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_subs_regs(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_adds_imm_regs(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_subs_imm_regs(const DecodedInstruction& decoded, Memory& memory);

    /* adds Rd, #imm */
    void decode_thumb16_adds_imm(DecodedInstruction& decoded);
    void execute_thumb16_adds_imm(const DecodedInstruction& decoded, Memory& memory);
    /* subs Rd, #imm */
    void decode_thumb16_subs_imm(DecodedInstruction& decoded);
    void execute_thumb16_subs_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_sp_add_sub_group(DecodedInstruction& decoded);
    void execute_thumb16_sp_add_imm(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_sp_sub_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_data_processing_reg(DecodedInstruction& decoded);    
    void execute_thumb16_ands_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_bitwise_xor_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cmp_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_bitwise_or(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_bit_clear_reg(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_add_rd_sp_imm(DecodedInstruction& decoded);
    void execute_thumb16_add_rd_sp_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_special_data_processing_group(DecodedInstruction& decoded);
    void execute_thumb16_special_add_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_special_mov_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_special_blx_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_special_bx_reg(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_uncond_branch(DecodedInstruction& decoded);
    void execute_thumb16_uncond_branch(const DecodedInstruction& decoded, Memory& memory);
    
    void decode_thumb16_push_misc_group(DecodedInstruction& decoded);
    void execute_thumb16_push(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_pop_misc_group(DecodedInstruction& decoded);
    void execute_thumb16_pop(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_ldr_word_imm(DecodedInstruction& decoded);
    void execute_thumb16_ldr_word_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_cond_branch_group(DecodedInstruction& decoded);
    void execute_thumb16_cond_branch_beq(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cond_branch_bne(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cond_branch_bcs(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cond_branch_bcc(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cond_branch_ble(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cond_branch_bge(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_logical_shift_left(DecodedInstruction& decoded);
    void execute_thumb16_logical_shift_left(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_logical_shift_right(DecodedInstruction& decoded);
    void execute_thumb16_logical_shift_right(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_cmp_imm(DecodedInstruction& decoded);
    void execute_thumb16_cmp_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_ldmia(DecodedInstruction& decoded);
    void execute_thumb16_ldmia(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_str_ldr_group(DecodedInstruction& decoded);
    void execute_thumb16_str_reg_byte(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_ldr_reg_byte(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_arith_shift_right(DecodedInstruction& decoded);
    void execute_thumb16_arith_shift_right(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_branch_group(DecodedInstruction& decoded);
    void execute_thumb32_branch_bl(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_load_store_multiple(DecodedInstruction& decoded);
    void execute_thumb32_stmia(const DecodedInstruction& decoded, Memory& memory);
    
    void decode_nop(DecodedInstruction& decoded);

    // Added by Codex
    void decode_thumb16_alu(DecodedInstruction& decoded);
    void execute_shift_reg(const DecodedInstruction& decoded, Memory& memory);
    void execute_adc(const DecodedInstruction& decoded, Memory& memory);
    void execute_sbc(const DecodedInstruction& decoded, Memory& memory);
    void execute_rsb(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cmn(const DecodedInstruction& decoded, Memory& memory);
    void execute_mul(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb32_div(const DecodedInstruction& decoded, Memory& memory);
    void execute_tst(const DecodedInstruction& decoded, Memory& memory);
    void execute_mvn(const DecodedInstruction& decoded, Memory& memory);
    void execute_cond_branch(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_register_group(DecodedInstruction& decoded);
    void execute_thumb32_clz(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb32_rbit(const DecodedInstruction& decoded, Memory& memory);

    void decode_extend(DecodedInstruction& decoded);
    void execute_extend(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_plain_imm(DecodedInstruction& decoded);
    void execute_thumb32_mov_imm(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb32_bitfield(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_data_processing(DecodedInstruction& decoded);
    void execute_thumb32_shift_imm(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_misc_group(DecodedInstruction& decoded);
    void execute_thumb16_compare_branch(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_it(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_cps(const DecodedInstruction& decoded, Memory& memory);
    void decode_hint(DecodedInstruction& decoded);
    void execute_hint(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_stmia(DecodedInstruction& decoded);
    void execute_load_store_multiple(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb16_load_store(DecodedInstruction& decoded);
    void decode_thumb32_load_store(DecodedInstruction& decoded);
    void decode_load_store(DecodedInstruction& decoded);
    void execute_load_store(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_exclusive(DecodedInstruction& decoded);
    void execute_thumb32_ldrex(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb32_strex(const DecodedInstruction& decoded, Memory& memory);

    void decode_thumb32_system(DecodedInstruction& decoded);
    void execute_thumb32_barrier(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb32_mrs(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb32_msr(const DecodedInstruction& decoded, Memory& memory);
    void execute_thumb16_svc(const DecodedInstruction& decoded, Memory& memory);

    void cpu_state(void) const;
};


