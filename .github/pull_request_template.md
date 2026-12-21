## What and why

## How I tested it
- [ ] `make -C firmware/shirenode/test_host`
- [ ] `cd software && pytest`
- [ ] `pio run -d firmware/shirenode` (firmware changes)
- [ ] On a bench or in the field (describe)

## Checklist
- [ ] Alert rule or SMS changes are in `software/src/shirealert/spec/` and the generated header is updated
- [ ] SMS texts fit 160 characters and say what to do
- [ ] No tokens, phone numbers or personal data
