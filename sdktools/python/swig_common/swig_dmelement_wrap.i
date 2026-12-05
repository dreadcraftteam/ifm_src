
/*
        Uncomment to re-enable add AddAttributeAs & GetValueAs to CDmElement
        Also below
%{

template < class T > CDmAttribute *AddAttributeElement( CDmElement *pDmElement, const char *pszAttributeName )
{
        return pDmElement->AddAttributeElement< T >( pszAttributeName );
}

template < class T > CDmAttribute *AddAttributeElementArray( CDmElement *pDmElement, const char *pszAttributeName )
{
        return pDmElement->AddAttributeElementArray< T >( pszAttributeName );
}

template < class T > T *CDmElement_GetValueElement( CDmElement *pDmElement, const char *pszAttributeName )
{
        return pDmElement->GetValueElement< T >( pszAttributeName );
}

template < class T > T *CDmAttribute_GetValueElement( CDmAttribute *pDmAttribute )
{
        return pDmAttribute->GetValueElement< T >();
}

%}

template < class T > CDmAttribute *AddAttributeElement( CDmElement *pDmElement, const char *pszAttributeName );
template < class T > CDmAttribute *AddAttributeElementArray( CDmElement *pDmElement, const char *pszAttributeName );
template < class T > T *CDmElement_GetValueElement( CDmElement *pDmElement, const char *pszAttributeName );
template < class T > T *CDmAttribute_GetValueElement( CDmAttribute *pDmAttribute );
*/

%define ELEMENT_WRAP( T )

/*
        Uncomment to re-enable add AddAttributeAs & GetValueAs to CDmElement

%template( CDmElement_AddAttributeAs ## T ) AddAttributeElement< C ## T >;
%template( CDmElement_AddAttributeAs ## T ## Array ) AddAttributeElementArray< C ## T >;

%template( CDmElement_GetValueAs ## T ) CDmElement_GetValueElement< C ## T >;
%template( CDmAttribute_GetValueAs ## T ) CDmAttribute_GetValueElement< C ## T >;
*/

/*
%template( GetValueAs ## T ## Array ) CDmAttribute::GetValue< CUtlVector< DmElementHandle_t > >;
%template( GetValueAs ## T ## Array ) CDmElement::GetValue< CUtlVector< DmElementHandle_t > >;
*/

/*
%pythoncode %{

datamodel.CDmElement.AddAttributeAs ## T = CDmElement_AddAttributeAs ## T
datamodel.CDmElement.AddAttributeAs ## T ## Array = CDmElement_AddAttributeAs ## T ## Array
datamodel.CDmElement.GetValueAs ## T = CDmElement_GetValueAs ## T
datamodel.CDmAttribute.GetValueAs ## T = CDmAttribute_GetValueAs ## T

%}

// This shouldn't be needed because of Element auto-promotion
%template( GetElementAs ## T ) GetElement< C ## T >;
*/

%ignore CDmElement::SetValue( const char *, const C ## T &, bool = true );

%ignore CastElement< C ## T >( const CDmElement * );

%template( CastElementAs ## T ) CastElement< C ## T >;

%pythoncode %{

# For backwards compatibility
datamodel.CastElementAs ## T = CastElementAs ## T

%}

%typemap(out) C ## T * {
        $result = NewSwigDmElement( $1 );
}

%enddef

%define USING_ELEMENT_FACTORY( T )
ELEMENT_WRAP( T )
%enddef
