# Next development steps after v0.4

1. Run and preserve the v0.4 nominal 10,000-cycle QNX trace.
2. Establish nominal residual distributions and adjust thresholds only with evidence.
3. v0.5: add controlled temperature, voltage, current and SOC sensor-channel perturbations in the plant without exposing ground truth to the supervisor.
4. v0.5: implement and validate residual signature tests for fault hypotheses.
5. v0.6: add deterministic fault isolation and a conservative integrity-based operating-envelope proposal; validate each action against independent plant ground truth.
6. v0.7: run matched baseline/integrity-enabled experiments, bias sweeps, repetitions, false-positive rate, detection latency and consequence metrics.
7. v0.8: add QNX scheduling/latency, process-failure and CPU-load evidence.
8. v0.9-v1.0: regression, reproducible experiment scripts, repository cleanup and hackathon demonstration.

AI-assisted classification remains optional. It must not be introduced until deterministic residuals, fault signatures and A/B evaluation are reproducible.
