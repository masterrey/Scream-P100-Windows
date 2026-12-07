@echo off
rem Example launcher (edit the paths). Needs Strata's control server.py that knows the qwen4 tokenizer (control >= 0.1.74.4).
set CUDA_DEVICE_ORDER=PCI_BUS_ID
python -I "%STRATA_SERVER_PY%" --engine strata --config "%~dp0profile-example.json" --port 8080 --host 0.0.0.0 --no-api-key
