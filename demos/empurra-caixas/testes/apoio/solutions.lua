-- SPDX-License-Identifier: MIT
-- A solução de cada fase, na ordem: `moves`, os passos, com maiúscula onde empurra; `floor`, o piso, que nenhuma solução fura; `pushes`, os empurrões.
return {
  {floor = 3, pushes = 2, moves = "rRR"},  -- 1, O primeiro empurrão
  {floor = 7, pushes = 4, moves = "rRRurDD"},  -- 2, A esquina
  {floor = 9, pushes = 3, moves = "rrrrruLLL"},  -- 3, A volta por trás
  {floor = 12, pushes = 6, moves = "rRRurDRlldRR"},  -- 4, A porta
  {floor = 16, pushes = 4, moves = "ulDrurrdLdlUlldR"},  -- 5, Um de cada lado
  {floor = 17, pushes = 7, moves = "LdldlluRuRDuRddLL"},  -- 6, O cotovelo
  {floor = 36, pushes = 14, moves = "ddrURurrdLLLdlluRuRRdLulDrrrruLLLddL"},  -- 7, A garrafa
  {floor = 38, pushes = 11, moves = "LullDlddrUrUdlluRuRlddrUrUdlluRuRlddrU"},  -- 8, Duas salas
  {floor = 43, pushes = 16, moves = "RRdrruurrdLulDLdlluRRRurrdLdLLuRdrUlllldRRR"},  -- 9, A gangorra
  {floor = 58, pushes = 17, moves = "LDlluRRdrrddllUdrruulLulldRRddrruuuLLdRurDDulllluRRRldddrR"},  -- 10, A chaminé
  {floor = 62, pushes = 23, moves = "RdRRUdlluRRUruulDrdrddLUlldRurUUlDrdLdlluRRuuuRddrddLUlldRurUU"},  -- 11, O gancho
  {floor = 75, pushes = 19, moves = "RurrDulldRRDrddlUlUdrruLuulldRurrDDldlUrruulDulldRddrdrUlluuurrdLDuulldRurD"},  -- 12, O funil
  {floor = 83, pushes = 25, moves = "rrrrddLddrUluULulldRdRluurDrruLdDDrUluuLdldRurDrddLLLrrUUluurrDLddrUllluluRRlddrruL"},  -- 13, O ferrolho
  {floor = 85, pushes = 25, moves = "UruLdLULuullddRdRUrrdLullluurrrDulllddrrRdrruLLLUruLulldddRdRUrrdLuuulLulDrrrddlUruLL"},  -- 14, A cauda
  {floor = 93, pushes = 35, moves = "UluRRRdLruRRRlddrruLdlULulldRRRdrruLuLLrrddlUlllulldRRRRuLLrrdRdrruLuLLdRurDlllluRRRllldlluRR"},  -- 15, A prateleira
  {floor = 103, pushes = 27, moves = "rrdDuurrDDLddrUUlLuullddRdRUrrdLullluurrrrDDllUdrruulLddrddrUUllldRurrddlUluuurrDDLddrUllUlluuRRllddrrU"},  -- 16, Os dois pilares
  {floor = 114, pushes = 40, moves = "rrrDDurrdLdLLLuLrdrrruulDLdldlluRuRRllddrUruRurrdLdLLuRdrUlldLdlluRuRRRuRlulllDlDRRRdrrUrUdldlUlllddrUluRRRURlddrU"},  -- 17, O armazém
  {floor = 140, pushes = 44, moves = "dlUlLuUlluurDRRldddLdlUUURlddrruUruurrdLrdLLLddlluuRuulDDrRddrrUULrruullDLDlluRdrRuurrddLddllllUUrrDullddrRuuluulDDrrRuurrdLrdLLruulDLDuLulD"},  -- 18, A estante
  {floor = 144, pushes = 40, moves = "LuullldDLddlluRdrUUruurrrddLLdLUdLdlluRRurrrruullllDlDRddlluRdrUluururrrrddlldLLUdrruLUddldlluRuuRuRRRllldlddRUrUdlluRuRRllddrrdLuUlldddrUUluRuR"},  -- 19, O quintal
  {floor = 173, pushes = 39, moves = "RDrUlldlddrrUdrUrruuLLDurrddlLdllluuruRRluurDDlldlddrrrurruuLLrrddllUddllluurRUdDrrruulLDurrddlLulluRRuulDDrddrruuLrddlluUlldRurrrddlldLUrrruullDulldRdRRlluurDluuurDDlldlddR"},  -- 20, O moinho
}
