# Archived integration notes

These notes are preserved in their original order. Later entries supersede some earlier observations. See the [current known issues](../known-issues.md) for the review status.

- GPS IOC declarations were added manually but have not been validated by CubeMX. Existing user-code initialization and interrupt handler could conflict with generated code; do not regenerate yet. GPS HAL error recovery, ring wraparound/overflow under concurrency and physical operation remain unverified. GPS UTC is available in the parser but existing telemetry still sends null.
- The sample number alone does not distinguish board restarts. Packet pairing and receiver restart behavior need a boot/session identifier and further testing.
- SD initialization failure remains unexplained. Diagnostic output and close handling are software changes, not hardware verification. FF command status can mean no response or command not reached.
- No SD mocks, physical GPS/LoRa/SD tests, CircuitPython runtime test, or STM32CubeIDE import/regeneration test have been performed.
- GPS error recovery and corrupted ring-buffer handling are not fully tested. RMC/GGA association uses a matching UTC second and 15-second freshness, not subsecond matching.
- Two firmware compiler warnings remain: unused loraVersion and DS3231_SetTime. Vite reports a large bundle.
- Build script and dashboard copy are not a field-ready release.

- USART1 configuration and regeneration remain unverified in CubeMX. The IRQ priority setting needs review under NVIC_PRIORITYGROUP_0. HAL callback/rearm error scenarios and concurrent ISR behavior have not been mocked or tested on hardware.
- Same-second conflicting GPS fix-status messages cannot be ordered by the current whole-second epoch rule; large time jumps may be rejected until the 15-second window expires.

- CubeMX disposable experiment confirmed the current IOC opens with USART1 disabled. Enabling asynchronous USART1 generates PA9 TX and PB7 RX, a second initializer and duplicate interrupt handler. Do not regenerate integrated project until the configuration and custom code are reconciled.
- Sequential mock HAL callback scenarios pass; true interrupt concurrency and physical reception remain unverified.

- Latest disposable regeneration with USART1 left disabled preserved the manual handler but added another PB7 GPIO initialization and a second FatFs implementation; CubeIDE build failed with 23 linker errors. The integrated project remains unsafe to regenerate. PA9 is not proven electrically unused on the actual Rev C shield.

- Telemetry v2 matching has no unique boot/session identifier; delayed packets from different boots with identical sample numbers may be paired. Do not treat this as field-ready.
- GPS UTC now travels over the v2 main frame when validated; hardware reception, CircuitPython library compatibility and live Web Serial/map behavior remain unverified. Vite build warns about a large chunk.
- CubeMX regeneration remains a known limitation. Keep USART1/PB7 manually managed as in the partner handoff; do not assign PA9 or regenerate before an independently reviewed reconciliation.

- Version 3 sessions depend on an intact, retained SESSION.DAT journal and SD honoring sync; replacement, rollback, loss, exhaustion, or damaged storage can repeat IDs. The explicitly requested version 2 fallback continues wireless telemetry without cross-boot matching protection. Feather high-water session state is volatile.
- CircuitPython version and adafruit_bus_device package presence on the Feather are unknown. No physical radio, SD journal, GPS or receiver testing has occurred.

- Latest safety audit supersedes prior risky-v2-pairing descriptions: sessionless v1/v2 mains are standalone, v2 motion is discarded, and transmitter omits motion without a committed session. Version 3 can still collide after journal rollback/card swap or storage failure despite an acknowledged sync. Receiver high-water state is volatile.
- Serial console script and startup guide have not been exercised on physical devices. CubeMX regeneration remains unsafe and the SD FatFs 3 failure remains unresolved.

- Dashboard SD-stop control was removed. The Feather LoRa receiver is receive-only; stopping SD logging requires a direct STM32 USB connection.
