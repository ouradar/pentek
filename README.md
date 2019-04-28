PX-10k Transceiver Software
===

The main program to operate the Pentek [Model 78621] digital transceiver board. This a PCIe variant of the 71621 digital transceiver, which utilizes a Virtex-6 FPGA. This software is hardware specific. In order to use the trigger module, a custom FPGA bit stream [p71621-mod] must be loaded to the main board (using the Pentek supplied flash load utility).

### Key Specifications ###
- Three 200-MHz 16-bit ADC (Min. x2 decimation, Max. BW = 100 MHz)
- Two 800-MHz 16-bit DAC (Max. BW = 200 MHz)
- One DUC (digial upconversion)
- Reference clock at 5 MHz or 10 MHz
- PCI Express Gen. 1 & 2
- Self triggering / gating ([p71621-mod])
- 8 external synchronized triggers ([p71621-mod])

This program uses the Pentek API to set up the nesessary operating parameters for the ADC and DAC. Once the raw I/Q data is collected, it is delivered to RadarKit for all subsequent processing for radar products.

Custom Bitstream
===

Flash the on-board FPGA with a custom bitstream developed by the ARRC. Then, set the DIP SW2 jumpers to boot from configuration #2.

```shell
flashload.out /root/p71621_radar.mcs -tLX240T -v2 -oepv
```

Installation / Compilation
===

```shell
make
```

### Choose a Configuration

This collection comes with some example configurations for various radar systems in the ARRC. Try the PX-1000 system to get started.

```shell
ln -s pref.example.conf pref.conf
```

Main Program
===

Transceiver daemon that runs continuously to operate the digital transceiver hardware. The control is fascilated through a text command line and binary datastream interface through port 10000.

### System Preferences

The main program looks for the file

```
pref.conf
```

for various system parameters. Some can be overriden by command line arguments.

### Usage

The main program is a command line tool.

```
Transceiver Daemon with Pentek 71621

trxd [options]

OPTIONS:
     Unless specifically stated, all options are interpreted in sequence. Some
     options can be specified multiples times for repetitions. For example, the
     verbosity is increased by repeating the option multiple times.

     All options can be set through the configuration file pref.conf, which is
     stored in the folder where the transceiver program resides. These options
     are provided as a means to quickly override some of them for quick tests.

  -c (--core) P,M,F (no space before or after ,)
         Sets the number of threads for pulse compression to P, the number of
         threads for moment product generator to M, and the number of threads
         for ring filter to F.
         If not specified, the default core counts are 8 / 4 / 2.

  -f (--prf) value
         Sets the default PRF to value
         This argument has no effect if it comes before -s option.

  -g (--gate-count) value
         Sets the gate count to value
         This argument has no effect if it comes before -s option.

  -h (--help)
         Shows this help text.

  -i (--internal-clock)
         Sets the digital transceiver to operate on internal clock.

  -p (--pedzy-host)
         Sets the host of pedzy pedestal controller.
         This option overrides the host specified in configuration file.

  -t (--tweeta-host)
         Sets the host of tweeta health relay.
         This option overrides the host specified in configuration file.

  -s (--system) level
         Overrides the system to one of the following levels:
          1 - 5-MHz 4,000 pulse gates, 2,000 ray gates (x2)
          2 - 10-MHz 10,000 pulse gates, 2,500 ray gates (x4)
          3 - 20-MHz 20,000 pulse gates, 2,500 ray gates (x8)
          4 - 50-MHz 50,000 pulse gates, 3,125 ray gates (x16)
          5 - 100-MHz 100,000 pulse gates, 3,125 ray gates (x32)

  -v (--verbose)
         Increases verbosity level, which can be specified multiple times.

trxd v1.4.2
```


### Programming Space

- main - main program
- trxd - interaction between RadarKit and trxd_fn.
- trxd_fn - interaction between Pentek API and trxd.
- trxd_trig - trigger module of the transceiver.
- trxd_pref - transceiver system preferences.


Dependencies
===

- [RadarKit]
- [p71621-mod]

[RadarKit]:https://git.arrc.ou.edu/cheo4524/radarkit
[p71621-mod]: https://git.arrc.ou.edu/cheo4524/p71621-user-app-container.git
[Model 78621]: https://www.pentek.com/products/detail.cfm?model=78621


ARRC Users
===

Reverse tunneling through `bumblebee.arrc.ou.edu` by adding the following lines to `.ssh/config`

NOTE: This set assumes the project is stored under `~/Developer/px10k`. You would need to chnage the path of the private SSH key if you made a copy to somewhere else.


```
host anastasia
    Hostname localhost
    User root
    Port 2201
    ProxyCommand ssh radar@bumblebee.arrc.ou.edu -i ~/.ssh/radar_id_rsa -W %h:%p
    LocalForward 10000 localhost:10000

host diana
    Hostname localhost
    User root
    Port 2206
    ProxyCommand ssh radar@bumblebee.arrc.ou.edu -i ~/.ssh/radar_id_rsa -W %h:%p
    LocalForward 10000 localhost:10000

host marina
    Hostname localhost
    User root
    Port 2211
    ProxyCommand ssh radar@bumblebee.arrc.ou.edu -i ~/.ssh/radar_id_rsa -W %h:%p
    LocalForward 10000 localhost:10000
```

Once these are added, you can login to the radar main host through the host alias. For example,

```shell
ssh anastasia
```

gets you into the main host of PX-1000, named `anastasia`.
