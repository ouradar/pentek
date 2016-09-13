PX-10,000 Transceiver Software
==============================

The main program to operate the Pentek 78621 digital transceiver board. This a PCIe variant of the 71621 digital transceiver, which utilizes a Virtex-6 FPGA.

### Key Specifications ###
- Three 200-MHz 16-bit ADC (Min. x2 decimation, Max. BW = 100 MHz)
- Two 800-MHz 16-bit DAC (Max. BW = 200 MHz)
- One DUC (digial upconversion)
- Reference clock at 5 MHz or 10 MHz
- PCI Express Gen. 1 & 2
- Self triggering / gating (custom FPGA)
- 8 external synchronized triggers (custom FPGA)

Theory of Operations
--------------------


Main Program
------------
`trxd` is the main transceiver daemon that runs continuously to operate the digital transceiver hardware.

Programming space
-----------------
- trxd - main program
- trxd_fn - interaction between Pentek API and main.

Dependency
----------


Compilation
-----------

