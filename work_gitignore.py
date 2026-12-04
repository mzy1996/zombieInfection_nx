# .gitignore for the game repo
open(".gitignore", "w", encoding="utf-8").write("""# Never commit game data
*.ipa
*.app/
Payload/
**/*.pack
**/*.pak
work/
build*/
*.nro
*.exe
*.log
__pycache__/
.venv/
""")
print("gitignore written")
