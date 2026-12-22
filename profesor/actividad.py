"""Actualiza en resumen.json lo estudiado cada día con el profesor, sin abrirlo.

La ventana principal lo lanza oculto al arrancar para sus estadísticas. Solo lee la base de datos.
Uso: python actividad.py <carpeta datos/profesor>
"""
import json
import sqlite3
import sys
from pathlib import Path

from banco import dias_de_estudio


def publicar(datos):
    """Devuelve True si ha cambiado algo en resumen.json."""
    datos = Path(datos)
    base, ruta = datos / 'profesor.sqlite', datos / 'resumen.json'
    if not base.exists():
        return False
    try:
        todos = json.loads(ruta.read_text(encoding='utf-8')) if ruta.exists() else {}
    except (OSError, ValueError):
        todos = {}
    db = sqlite3.connect(f'{base.resolve().as_uri()}?mode=ro', uri=True, timeout=5)
    try:
        codigos = [f[0] for f in db.execute('SELECT asignatura FROM preguntas UNION SELECT asignatura FROM estudio '
                                            'UNION SELECT asignatura FROM repasos') if f[0]]
        nuevos = {c: dias_de_estudio(db, c) for c in codigos}
    finally:
        db.close()
    cambios = False
    for codigo, dias in nuevos.items():
        if dias and todos.get(codigo, {}).get('dias') != dias:
            todos.setdefault(codigo, {})['dias'] = dias
            cambios = True
    if cambios:
        temporal = ruta.with_suffix('.act.tmp')
        temporal.write_text(json.dumps(todos, ensure_ascii=False, indent=1), encoding='utf-8')
        temporal.replace(ruta)
    return cambios


if __name__ == '__main__':
    try:
        publicar(sys.argv[1])
    except (sqlite3.Error, OSError, IndexError) as e:
        print(e, file=sys.stderr)
        sys.exit(1)
