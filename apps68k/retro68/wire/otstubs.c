/*
 * Stand-ins for Open Transport 1.3's client libraries, to link against
 * (original). Never run: they only give the linker the names, so Wire
 * imports them from "OTClientLib", "OTClientUtilLib" and
 * "OTInetClientLib" (and OTCloseProvider, which Retro68's OpenTransportLib
 * lacks: it has only the private entry point behind it). Ninefold supplies the libraries themselves
 * (src/mac68k/opentransport.inc). Each library exports the names in its
 * .exp file.
 */
void InitOpenTransportInContext(void) {}
void CloseOpenTransportInContext(void) {}
void OTOpenEndpointInContext(void) {}
void OTAsyncOpenEndpointInContext(void) {}
void OTAllocInContext(void) {}
void OTCloseProvider(void) {}
void OTAllocMemInContext(void) {}
void OTOpenInternetServicesInContext(void) {}
void OTAsyncOpenInternetServicesInContext(void) {}
