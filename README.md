PX-10k Transceiver Software
===========================

The main program to operate the Pentek 78621 digital transceiver board. This a PCIe variant of the 71621 digital transceiver, which utilizes a Virtex-6 FPGA. This software is hardware specific.

### Key Specifications ###
- Three 200-MHz 16-bit ADC (Min. x2 decimation, Max. BW = 100 MHz)
- Two 800-MHz 16-bit DAC (Max. BW = 200 MHz)
- One DUC (digial upconversion)
- Reference clock at 5 MHz or 10 MHz
- PCI Express Gen. 1 & 2
- Self triggering / gating (custom FPGA)
- 8 external synchronized triggers (custom FPGA)

This program uses the Pentek API to set up the nesessary operating parameters for the ADC and DAC. Once the raw I/Q data is collected, it is delivered to RadarKit for all subsequent processing for radar products.

Main Program
============

Transceiver daemon that runs continuously to operate the digital transceiver hardware. The control is fascilated through a text command line and binary datastream interface through port 10000.


Usage
=====

The main program is a command line tool.

```shell
trxd [OPTIONS]

-v   increases verbosity
-r   records raw IQ data
``````


Programming Space
=================

- main - main program
- trxd - interaction between RadarKit and trxd_fn.
- trxd_fn - interaction between Pentek API and trxd.
- trxd_trig - trigger module of the transceiver.


Dependencies
============

- [RadarKit]

[RadarKit]:https://git.arrc.ou.edu/cheo4524/radarkit


Compilation
===========

```shell
make
``````

