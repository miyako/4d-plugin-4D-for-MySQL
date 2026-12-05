// 4D for MySQL: 4D adapter layer.
//
// Each command function converts 4D parameters to UTF-8/typed C++ values,
// calls fdm::Engine and writes the result back through the 4D Plugin SDK.
// The selector numbers follow the order of manifest.json (1-based).
#ifndef MYSQL_4DPLUGIN_H
#define MYSQL_4DPLUGIN_H

#include "4DPluginAPI.h"

namespace mysql_plugin {

void MySQL_Connect(PA_PluginParameters params);
void MySQL_LastConnectFailure(PA_PluginParameters params);
void MySQL_Close(PA_PluginParameters params);
void MySQL_AddIntegerParameter(PA_PluginParameters params);
void MySQL_AddLongintParameter(PA_PluginParameters params);
void MySQL_AddRealParameter(PA_PluginParameters params);
void MySQL_AddStringParameter(PA_PluginParameters params);
void MySQL_AddTextParameter(PA_PluginParameters params);
void MySQL_AddDateParameter(PA_PluginParameters params);
void MySQL_AddPictureParameter(PA_PluginParameters params);
void MySQL_AddBlobParameter(PA_PluginParameters params);
void MySQL_Select(PA_PluginParameters params);
void MySQL_Execute(PA_PluginParameters params);
void MySQL_ErrorCode(PA_PluginParameters params);
void MySQL_ErrorString(PA_PluginParameters params);
void MySQL_FieldCount(PA_PluginParameters params);
void MySQL_GetFieldName(PA_PluginParameters params);
void MySQL_NextRow(PA_PluginParameters params);
void MySQL_GetStringField(PA_PluginParameters params);
void MySQL_GetDateField(PA_PluginParameters params);
void MySQL_GetIntegerField(PA_PluginParameters params);
void MySQL_GetLongIntField(PA_PluginParameters params);
void MySQL_GetTextField(PA_PluginParameters params);
void MySQL_GetRealField(PA_PluginParameters params);
void MySQL_GetTimeField(PA_PluginParameters params);
void MySQL_GetPictureField(PA_PluginParameters params);
void MySQL_GetBlobField(PA_PluginParameters params);
void MySQL_CloseSelect(PA_PluginParameters params);

}  // namespace mysql_plugin

#endif
