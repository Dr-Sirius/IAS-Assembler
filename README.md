# IAS-Assembler
An Assembler for the Von Neumann IAS computer Instruction Set. It implements all 21 instructions, and assembles them down to "machine code" readable by the <ins>[IAS-Emulator](https://github.com/Dr-Sirius/IAS-Emulator)</ins>.

# Why?
I created an <ins>[IAS-Emulator](https://github.com/Dr-Sirius/IAS-Emulator)</ins>, however the only means to write programs was by hand in the actual code of the program. As a solution to my suffering I built this assembler. The assembler takes a source file and converts it into binary files readable by the emulator. Making it much easier to write programs.

# How do you use it?
## Source File
Create a source file with a `.is` extension 
> this is not required, it can be any extension.

The syntax follows the [IAS instruction set architecture](examples/README.md#ias-instruction-set)
> sample programs in the [examples](examples) directory

## Assembling & Usage
### Assembling

Assembling a program is as easy as running
```
iasm <source-file>.is
```
If the program assembles correctly, it should output
```
Assembling Success
```
and two files should be created
```
<source-file>.imm <source-file>.iim
```

> `.imm` stands for IAS memory map & `iim` stands for IAS instruction map

### Assembling Errors
Using the `-warn-xxx` class of options will output any issues with the program, including warnings and errors.

Assuming the errors are not critical, the program will assemble successfully.

However, the assembled program may not behave correctly when ran using the [IAS-Emulator](https://github.com/Dr-Sirius/IAS-Emulator)

Using the `-failw=\<num\>` option will cause the assembler to fail when the error count is equal-to or greater than the provided number

### Usage
The assembler has support for command line args with the following options
| Option         | Description                                                    |
| :------------  | :---------------                                               |
| -help          | Displays options and usage for assembler                       |
| -warn-num      | Output warning if program has multiple errors                  |
| -warn-line     | Output invalid OPCODES and the line number in source           |
| -warn-over     | Output warning if different lines overwrite memory addresses   |
| -show-instr    | Output instructions in binary                                  |
| -show-line     | Show entire line where error occured                           |
| -failw=\<num\> | Fail assembling when error count >= number                     |

Usage of the args looks like
`Usage: iasm [options] <IAS source file>`

## Running a program
Running a program requires the [IAS-Emulator](https://github.com/Dr-Sirius/IAS-Emulator) 

Example of running a program can be found [here](https://github.com/Dr-Sirius/IAS-Emulator/blob/main/README.md#usage) 




# Requirments
- C++23 compatable compiler

# Building
The program can be built by calling
```
make
```
By default, the assembler is built with g++/gcc
