# Next steps after first three-process run

1. Confirm all three executables build on the user's QNX SDP.
2. Run the two servers and 100-cycle plant client on the QNX VMware target.
3. Save stdout from all three processes as the baseline integration log.
4. Add plant telemetry CSV file output or a clean host-side capture process.
5. Implement a separate independent thermal observer in the supervisor using only reported measurements and its own reduced-order model.
6. Add configurable negative battery-temperature sensor bias in the plant.
7. Compare local-only and integrity-monitor-enabled runs with matched drive cycles/seeds.
8. Add nominal false-positive tests, bias sweep, detection latency, and actual plant temperature/current consequence metrics.
