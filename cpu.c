#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */

    uint64_t pos=cpu->pc+1;
    int need_reg=0;
    int need_valC=0;

    cpu->rA=RNONE;
    cpu->rB=RNONE;
    cpu->valC=0;

    switch(cpu->icode)
    {
        case I_HALT:
            if(cpu->ifun != 0)
            {
                cpu->stat=INS;
                return;
            }
            cpu->stat=HLT;
            return;

        case I_NOP:
        case I_RET:
            if(cpu->ifun != 0)
            {
                cpu->stat=INS;
                return;
            }
            break;

        case I_RRMOVQ:
        if(cpu->ifun>6)
        {
            cpu->stat=INS;
            return;
        } 
        need_reg=1;
        break;

        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
            if(cpu->ifun != 0)
            {
                cpu->stat=INS;
                return;
            }
            need_reg=1;
            need_valC=1;
            break;

        case I_ALU:
            if(cpu->ifun > 3)
            {
                cpu->stat=INS;
                return;
            }
            need_reg=1;
            break;

        case I_JMP:
            if(cpu->ifun>6)
            {
                cpu->stat=INS;
                return;
            }
            need_valC=1;
            break;

        case I_CALL:
            if(cpu->ifun != 0)
            {
                cpu->stat=INS;
                return;
            }
            need_valC=1;
            break;

        case I_PUSHQ:
        case I_POPQ:
            if(cpu->ifun != 0)
            {
                cpu->stat=INS;
                return;
            }
            need_reg=1;
            break;

        default:
        cpu->stat=INS;
        return;
            
    }

    if(need_reg)
    {
        uint64_t reg_byte=read_mem(cpu,pos,1);
        if(cpu->stat != AOK)
        {
            return;
        }
        pos=pos+1;

        cpu->rA=(int)(reg_byte >> 4);
        cpu->rB=(int)(reg_byte & 15);

        switch(cpu->icode)
        {
        case I_IRMOVQ:
            if(cpu->rA != RNONE || cpu->rB == RNONE)
        {
            cpu->stat=INS;
            return;
        }
        break;

        case I_PUSHQ:
        case I_POPQ:
            if(cpu->rA==RNONE || cpu->rB != RNONE)
            {
                cpu->stat=INS;
                return;
            }
            break;

        case I_RRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
        case I_ALU:
            if(cpu->rA==RNONE || cpu->rB == RNONE)
            {
                cpu->stat=INS;
                return;
            }
            break;

        default:
            break;
        }
    }

    if(need_valC)
    {
        cpu->valC=read_mem(cpu,pos,8);
        if(cpu->stat != AOK)
        {
            return;
        }
        pos=pos+8;
    }

    cpu->valP=pos; 
}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的值写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */
    
    cpu->valA=0;
    cpu->valB=0;

    switch(cpu->icode)
    {
        case I_RRMOVQ:
            cpu->valA=cpu->reg[cpu->rA];
            break;

        case I_RMMOVQ:
        case I_ALU:
            cpu->valA=cpu->reg[cpu->rA];
            cpu->valB=cpu->reg[cpu->rB];
            break;

        case I_MRMOVQ:
            cpu->valB=cpu->reg[cpu->rB];
            break;

        case I_PUSHQ:
            cpu->valA=cpu->reg[cpu->rA];
            cpu->valB=cpu->reg[RSP];
            break;

        case I_POPQ:
        case I_RET:
            cpu->valA=cpu->reg[RSP];
            cpu->valB=cpu->reg[RSP];
            break;

        case I_CALL:
            cpu->valB=cpu->reg[RSP];
            break;

        default:
            break;

    }
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
    cpu->valE = 0;
    cpu->cnd = 0;

    switch(cpu->icode)
    {
        case I_IRMOVQ:
            cpu->valE=cpu->valC;
            break;

        case I_RRMOVQ:
            cpu->valE=cpu->valA;
            cpu->cnd=check_cond(cpu,cpu->ifun);
            break;

        case I_RMMOVQ:
        case I_MRMOVQ:
            cpu->valE=cpu->valB+cpu->valC;
            break;

        case I_PUSHQ:
        case I_CALL:
             cpu->valE=cpu->valB-8;
             break;

        case I_POPQ:
        case I_RET:
            cpu->valE=cpu->valB+8;
            break;

        case I_JMP:
            cpu->cnd=check_cond(cpu,cpu->ifun);
            break;

        case I_ALU:
        {
            switch(cpu->ifun)
            {
                case 0:
                    cpu->valE=cpu->valA+cpu->valB;
                    break;

                case 1:
                    cpu->valE=cpu->valB-cpu->valA;
                    break;

                case 2:
                    cpu->valE=cpu->valB & cpu->valA;
                    break;

                case 3:
                    cpu->valE=cpu->valB ^ cpu->valA;
                    break;

                default:
                break;
            }

            int signA=(int)(cpu->valA >> 63);
            int signB=(int)(cpu->valB >> 63);
            int signE=(int)(cpu->valE >> 63);

            cpu->zf=(cpu->valE==0);
            cpu->sf=signE;

            if(cpu->ifun==0)
            {
                cpu->of=(signA==signB)&&(signE!=signB);
            }
            else if(cpu->ifun==1)
            {
                cpu->of=(signA!=signB)&&(signE!=signB);
            }
            else{
                cpu->of=0;
            }
            break;
        }

        default:
            break;
    }
}

void memory_stage(CPU *cpu)
{
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */
    cpu->valM = 0;

    switch(cpu->icode)
    {
        case I_RMMOVQ:
        case I_PUSHQ:
            write_mem(cpu,cpu->valE,8,cpu->valA);
            break;

        case I_CALL:
            write_mem(cpu,cpu->valE,8,cpu->valP);
            break;
        
        case I_MRMOVQ:
           cpu->valM=read_mem(cpu,cpu->valE,8);
           break;

        case I_POPQ:
        case I_RET:
            cpu->valM=read_mem(cpu,cpu->valA,8);
            break;

        default:
        break;

    }
}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    (void)cpu;

    switch(cpu->icode)
    {
        case I_IRMOVQ:
        case I_ALU:
            cpu->reg[cpu->rB]=cpu->valE;
            break;

        case I_RRMOVQ:
            if(cpu->cnd){
                cpu->reg[cpu->rB]=cpu->valE;
            }
            break;

        case I_MRMOVQ:
            cpu->reg[cpu->rA]=cpu->valM;
            break;

        case I_PUSHQ:
        case I_CALL:
        case I_RET:
            cpu->reg[RSP]=cpu->valE;
            break;

        case I_POPQ:
            cpu->reg[RSP]=cpu->valE;
            cpu->reg[cpu->rA]=cpu->valM;
            break;

        default:
            break;

    }
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、条件跳转、ret 或顺序执行选择下一条指令的地址。 */
    (void)cpu;

    switch(cpu->icode)
    {
        case I_CALL:
            cpu->pc=cpu->valC;
            break;

        case I_RET:
            cpu->pc=cpu->valM;
            break;

        case I_JMP:
            if(cpu->cnd)
        {
            cpu->pc=cpu->valC;
        }
            else{
            cpu->pc=cpu->valP;
        }
            break;

        default:
            cpu->pc=cpu->valP;
            break;
    }
}
