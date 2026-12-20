"""Use the normal TJS storage dispatcher for the startup entry as well."""
from pathlib import Path
import sys

def patch(source):
    call = "            TVPExecuteStorage(TVPStartupScriptName);"
    probe = '''            iTJSTextReadStream *stream = TVPCreateTextStreamForRead(place, "");
            stream->Destruct();
''' + call
    if source.count(probe) != 1:
        raise ValueError("Unexpected startup dispatch")
    dispatch = source.split("void TVPExecuteStorage(const ttstr &name, iTJSDispatch2 *context,",1)[1].split(probe,1)[0]
    if not (dispatch.index("TVPScriptEngine->LoadByteCode(") <
            dispatch.index("if(isbytecode)") < dispatch.index("\n                return;") <
            dispatch.index("TVPCreateTextStreamForRead(")):
        raise ValueError("Storage dispatcher must try bytecode before text")
    return source.replace(probe, '''            // The normal loader already checks bytecode and converts text if needed.
''' + call)

if __name__ == "__main__":
    file = Path(sys.argv[1]) / "cpp/core/base/ScriptMgnIntf.cpp"
    file.write_text(patch(file.read_text()))
