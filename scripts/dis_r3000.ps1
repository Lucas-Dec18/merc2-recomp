# Minimal MIPS R3000 (IOP) disassembler for "ADDR: WORD" dumps (analysis helper, no game data in this file).
# Usage: .\dis_r3000.ps1 -In dump.txt [-Out out.txt]
param([Parameter(Mandatory)][string]$In, [string]$Out)

$reg = 'zero','at','v0','v1','a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7',
       's0','s1','s2','s3','s4','s5','s6','s7','t8','t9','k0','k1','gp','sp','fp','ra'
function Rn($n) { '$' + $reg[$n] }

$lines = foreach ($line in Get-Content $In) {
    if ($line -notmatch '^\s*([0-9A-Fa-f]+):\s*([0-9A-Fa-f]{8})') { continue }
    $addr = [Convert]::ToUInt32($Matches[1], 16)
    $w = [Convert]::ToUInt32($Matches[2], 16)
    $op = ($w -shr 26) -band 0x3F
    $rs = ($w -shr 21) -band 0x1F
    $rt = ($w -shr 16) -band 0x1F
    $rd = ($w -shr 11) -band 0x1F
    $sh = ($w -shr 6) -band 0x1F
    $fn = $w -band 0x3F
    $imm = $w -band 0xFFFF
    $simm = if ($imm -ge 0x8000) { $imm - 0x10000 } else { $imm }
    $tgt = (($w -band 0x3FFFFFF) -shl 2)
    $btgt = [int64]$addr + 4 + ($simm * 4)
    $t = switch ($op) {
        0 {
            switch ($fn) {
                0 { if ($w -eq 0) { 'nop' } else { "sll {0}, {1}, {2}" -f (Rn $rd), (Rn $rt), $sh } }
                2 { "srl {0}, {1}, {2}" -f (Rn $rd), (Rn $rt), $sh }
                3 { "sra {0}, {1}, {2}" -f (Rn $rd), (Rn $rt), $sh }
                4 { "sllv {0}, {1}, {2}" -f (Rn $rd), (Rn $rt), (Rn $rs) }
                6 { "srlv {0}, {1}, {2}" -f (Rn $rd), (Rn $rt), (Rn $rs) }
                8 { "jr {0}" -f (Rn $rs) }
                9 { "jalr {0}, {1}" -f (Rn $rd), (Rn $rs) }
                12 { 'syscall' }
                16 { "mfhi {0}" -f (Rn $rd) }
                18 { "mflo {0}" -f (Rn $rd) }
                24 { "mult {0}, {1}" -f (Rn $rs), (Rn $rt) }
                25 { "multu {0}, {1}" -f (Rn $rs), (Rn $rt) }
                26 { "div {0}, {1}" -f (Rn $rs), (Rn $rt) }
                27 { "divu {0}, {1}" -f (Rn $rs), (Rn $rt) }
                32 { "add {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                33 { if ($rt -eq 0) { "move {0}, {1}" -f (Rn $rd), (Rn $rs) } else { "addu {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) } }
                34 { "sub {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                35 { "subu {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                36 { "and {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                37 { "or {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                38 { "xor {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                39 { "nor {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                42 { "slt {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                43 { "sltu {0}, {1}, {2}" -f (Rn $rd), (Rn $rs), (Rn $rt) }
                default { ".word 0x{0:X8}" -f $w }
            }
        }
        1 { $n = if ($rt -eq 0) { 'bltz' } elseif ($rt -eq 1) { 'bgez' } elseif ($rt -eq 16) { 'bltzal' } elseif ($rt -eq 17) { 'bgezal' } else { 'b?' }
            "{0} {1}, 0x{2:X}" -f $n, (Rn $rs), $btgt }
        2 { "j 0x{0:X}" -f $tgt }
        3 { "jal 0x{0:X}" -f $tgt }
        4 { if ($rs -eq 0 -and $rt -eq 0) { "b 0x{0:X}" -f $btgt } else { "beq {0}, {1}, 0x{2:X}" -f (Rn $rs), (Rn $rt), $btgt } }
        5 { "bne {0}, {1}, 0x{2:X}" -f (Rn $rs), (Rn $rt), $btgt }
        6 { "blez {0}, 0x{1:X}" -f (Rn $rs), $btgt }
        7 { "bgtz {0}, 0x{1:X}" -f (Rn $rs), $btgt }
        8 { "addi {0}, {1}, {2}" -f (Rn $rt), (Rn $rs), $simm }
        9 { if ($rs -eq 0) { "li {0}, {1}" -f (Rn $rt), $simm } else { "addiu {0}, {1}, {2}" -f (Rn $rt), (Rn $rs), $simm } }
        10 { "slti {0}, {1}, {2}" -f (Rn $rt), (Rn $rs), $simm }
        11 { "sltiu {0}, {1}, {2}" -f (Rn $rt), (Rn $rs), $simm }
        12 { "andi {0}, {1}, 0x{2:X}" -f (Rn $rt), (Rn $rs), $imm }
        13 { "ori {0}, {1}, 0x{2:X}" -f (Rn $rt), (Rn $rs), $imm }
        14 { "xori {0}, {1}, 0x{2:X}" -f (Rn $rt), (Rn $rs), $imm }
        15 { "lui {0}, 0x{1:X}" -f (Rn $rt), $imm }
        16 { "cop0 0x{0:X8}" -f $w }
        32 { "lb {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        33 { "lh {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        35 { "lw {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        36 { "lbu {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        37 { "lhu {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        40 { "sb {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        41 { "sh {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        43 { "sw {0}, {1}({2})" -f (Rn $rt), $simm, (Rn $rs) }
        default { ".word 0x{0:X8}" -f $w }
    }
    "{0:X}: {1:X8}  {2}" -f $addr, $w, $t
}
if ($Out) { $lines | Out-File $Out -Encoding ascii } else { $lines }
