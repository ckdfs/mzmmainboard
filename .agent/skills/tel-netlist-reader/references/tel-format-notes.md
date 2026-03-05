# TEL Netlist Format Notes

## Typical Sections

- `$PACKAGES`: package/part/value rows with reference designators after `;`
- `$A_PROPERTIES`: optional properties block (can be empty)
- `$NETS`: net-to-node connections
- `$SCHEDULE`, `$END`: trailer markers

## Line Shapes

Package row (common):

```text
<footprint> ! <part> ! <value> ; <refdes...>
```

Net row (common):

```text
<net_name> ; <Ref.Pin> <Ref.Pin> ...
```

Multiline net continuation:

```text
GND ; C1.2 C2.1 ... ,
      U1.12 U1.18 ...
```

## Parsing Guidance

- Treat `;` as the split point between key and list payload.
- Treat `,` and whitespace as equivalent separators in node lists.
- Keep net names as-is except trimming quotes and outer spaces.
- Parse only `Ref.Pin` tokens into component-pin mapping; keep other tokens in raw net lists.

## Useful Queries After Parsing

- Find all nodes on a named net (`GND`, `VDD`, `SWDIO`, etc.)
- Find all nets touched by a component (`U1`, `CN1`, etc.)
- Identify high-fanout nets and likely power rails
- Trace a named signal between connector and MCU pin
